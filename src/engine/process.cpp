#include "engine/process.hpp"

#include <windows.h>

#include <algorithm>
#include <array>
#include <format>
#include <limits>
#include <utility>
#include <vector>

namespace theia::engine {
namespace {

// Large enough that a command never waits for the child to read; engines read promptly anyway.
constexpr DWORD kPipeSize = 64 * 1024;

struct HandleCloser {
    void operator()(HANDLE handle) const noexcept { CloseHandle(handle); }
};
using UniqueHandle = std::unique_ptr<void, HandleCloser>;

/// The calling thread's last Windows error, as a message for the user.
std::unexpected<std::string> failure() {
    const DWORD error = GetLastError();
    std::array<char, 512> text{};
    const DWORD length =
        FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error,
                       0, text.data(), static_cast<DWORD>(text.size()), nullptr);
    std::string_view reason{text.data(), length};
    while (reason.ends_with('\n') || reason.ends_with('\r') || reason.ends_with('.')) {
        reason.remove_suffix(1);
    }
    return std::unexpected(std::format("Cannot start the engine: {}.", reason));
}

struct Pipe {
    UniqueHandle read;
    UniqueHandle write;
};

/// A pipe for one direction. The child's end is inheritable; ours is not, so no other child
/// started from this program can hold it open.
std::expected<Pipe, std::string> makePipe(bool childReads) {
    SECURITY_ATTRIBUTES inheritable{.nLength = sizeof(SECURITY_ATTRIBUTES),
                                    .lpSecurityDescriptor = nullptr,
                                    .bInheritHandle = TRUE};
    HANDLE read = nullptr;
    HANDLE write = nullptr;
    if (CreatePipe(&read, &write, &inheritable, kPipeSize) == FALSE) {
        return failure();
    }
    Pipe pipe{UniqueHandle{read}, UniqueHandle{write}};
    HANDLE ourEnd = childReads ? write : read;
    SetHandleInformation(ourEnd, HANDLE_FLAG_INHERIT, 0);
    return pipe;
}

/// A job that ends its processes when its last handle closes.
std::expected<UniqueHandle, std::string> makeJob() {
    UniqueHandle job{CreateJobObjectW(nullptr, nullptr)};
    if (!job) {
        return failure();
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits,
                                sizeof(limits)) == FALSE) {
        return failure();
    }
    return job;
}

/// The attributes the child starts with: it inherits exactly `inherited` and nothing else, and it
/// belongs to `job` from its first instruction.
class StartAttributes {
public:
    StartAttributes(std::array<HANDLE, 2>& inherited, HANDLE& job) {
        SIZE_T size = 0;
        InitializeProcThreadAttributeList(nullptr, 2, 0, &size);
        storage_.resize(size);
        if (InitializeProcThreadAttributeList(list(), 2, 0, &size) == FALSE) {
            return;
        }
        initialized_ = true;
        valid_ = UpdateProcThreadAttribute(list(), 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                           static_cast<void*>(inherited.data()), sizeof(inherited),
                                           nullptr, nullptr) != FALSE &&
                 UpdateProcThreadAttribute(list(), 0, PROC_THREAD_ATTRIBUTE_JOB_LIST,
                                           static_cast<void*>(&job), sizeof(job), nullptr,
                                           nullptr) != FALSE;
    }
    StartAttributes(const StartAttributes&) = delete;
    StartAttributes& operator=(const StartAttributes&) = delete;
    ~StartAttributes() {
        if (initialized_) {
            DeleteProcThreadAttributeList(list());
        }
    }

    [[nodiscard]] bool valid() const noexcept { return valid_; }
    [[nodiscard]] LPPROC_THREAD_ATTRIBUTE_LIST list() noexcept {
        return reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage_.data());
    }

private:
    std::vector<std::byte> storage_;
    bool initialized_ = false;
    bool valid_ = false;
};

} // namespace

struct Process::Handles {
    UniqueHandle job; // Declared first, destroyed last: closing it ends the child.
    UniqueHandle process;
    UniqueHandle input;  // Our end of the child's standard input.
    UniqueHandle output; // Our end of the child's standard output and error.
};

std::expected<Process, std::string> Process::start(const std::filesystem::path& program) {
    auto job = makeJob();
    if (!job) {
        return std::unexpected(job.error());
    }
    auto input = makePipe(/*childReads=*/true);
    if (!input) {
        return std::unexpected(input.error());
    }
    auto output = makePipe(/*childReads=*/false);
    if (!output) {
        return std::unexpected(output.error());
    }

    std::array<HANDLE, 2> inherited = {input->read.get(), output->write.get()};
    HANDLE jobHandle = job->get();
    StartAttributes attributes{inherited, jobHandle};
    if (!attributes.valid()) {
        return failure();
    }

    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = input->read.get();
    startup.StartupInfo.hStdOutput = output->write.get();
    startup.StartupInfo.hStdError = output->write.get();
    startup.lpAttributeList = attributes.list();

    std::wstring commandLine = std::format(L"\"{}\"", program.native());
    const std::wstring folder = program.parent_path().native();
    PROCESS_INFORMATION started{};
    if (CreateProcessW(program.c_str(), commandLine.data(), nullptr, nullptr, TRUE,
                       EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, nullptr,
                       folder.empty() ? nullptr : folder.c_str(), &startup.StartupInfo,
                       &started) == FALSE) {
        return failure();
    }
    CloseHandle(started.hThread);

    // The child's ends now belong to the child; input->read and output->write close here, so the
    // output pipe reports end of file as soon as the child exits.
    return Process{std::make_unique<Handles>(Handles{.job = std::move(*job),
                                                     .process = UniqueHandle{started.hProcess},
                                                     .input = std::move(input->write),
                                                     .output = std::move(output->read)})};
}

Process::Process(std::unique_ptr<Handles> handles) noexcept : handles_(std::move(handles)) {}
Process::Process(Process&&) noexcept = default;
Process& Process::operator=(Process&&) noexcept = default;
Process::~Process() = default;

bool Process::write(std::string_view text) noexcept {
    while (!text.empty()) {
        DWORD written = 0;
        const auto chunk = static_cast<DWORD>(
            std::min<std::size_t>(text.size(), std::numeric_limits<DWORD>::max()));
        if (WriteFile(handles_->input.get(), text.data(), chunk, &written, nullptr) == FALSE) {
            return false;
        }
        text.remove_prefix(written);
    }
    return true;
}

std::size_t Process::read(std::span<char> buffer) noexcept {
    DWORD received = 0;
    const auto capacity =
        static_cast<DWORD>(std::min<std::size_t>(buffer.size(), std::numeric_limits<DWORD>::max()));
    if (ReadFile(handles_->output.get(), buffer.data(), capacity, &received, nullptr) == FALSE) {
        return 0; // ERROR_BROKEN_PIPE: the child has exited.
    }
    return received;
}

bool Process::waitForExit(std::chrono::milliseconds timeout) noexcept {
    return WaitForSingleObject(handles_->process.get(), static_cast<DWORD>(timeout.count())) ==
           WAIT_OBJECT_0;
}

void Process::terminate() noexcept {
    TerminateJobObject(handles_->job.get(), 1);
    WaitForSingleObject(handles_->process.get(), INFINITE);
}

std::optional<std::uint32_t> Process::exitCode() const noexcept {
    if (WaitForSingleObject(handles_->process.get(), 0) != WAIT_OBJECT_0) {
        return std::nullopt;
    }
    DWORD code = 0;
    GetExitCodeProcess(handles_->process.get(), &code);
    return code;
}

} // namespace theia::engine
