#include "scenes/colors/command.hpp"

int wmain(int argc, wchar_t** argv) {
    return wow::cli::run_cli(argc, argv, "wow_colors", {&wow::cli::colors_command});
}
