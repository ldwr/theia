# Third-party components

Theia's own code is MIT licensed (see `LICENSE`). It builds on the components below. Libraries are
fetched at configure time, pinned to exact versions and verified by SHA-256 in
`cmake/Dependencies.cmake`; none are stored in this repository.

| Component | Version | Used for | License |
|---|---|---|---|
| [GLFW](https://www.glfw.org/) | 3.5.1 | window, input, OpenGL context | zlib |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.93.1 | user interface | MIT |
| [nanosvg](https://github.com/memononen/nanosvg) | commit `239e102` | rasterising the piece SVGs | zlib |
| [toml++](https://github.com/marzer/tomlplusplus) | 3.5.1 | lesson, settings and progress files | MIT |
| [miniaudio](https://github.com/mackron/miniaudio) | 0.11.26 | sound | public domain or MIT-0 |
| [doctest](https://github.com/doctest/doctest) | 2.5.3 | unit tests (not shipped) | MIT |

Coming with features not built yet:

| Component | Used for | License |
|---|---|---|
| [Stockfish](https://stockfishchess.org/) | opponent and analysis, run as a separate program | GPLv3 |
| cburnett chess pieces | piece artwork | CC BY-SA 3.0 |
| [Inter](https://rsms.me/inter/) | UI font | SIL OFL 1.1 |
| [Lichess puzzle database](https://database.lichess.org/#puzzles) | puzzles | CC0 |

Distribution packages include the full license text of every component they contain.
