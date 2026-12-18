add_executable(theia
    main.cpp)

target_link_libraries(theia PRIVATE theia::ui)
theia_target_defaults(theia)

# Optimised builds are GUI-subsystem programs with no console window. Debug builds keep the
# console so diagnostics on stderr stay visible.
set_target_properties(theia PROPERTIES WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>)
