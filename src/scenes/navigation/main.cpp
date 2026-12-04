#include "scenes/navigation/command.hpp"

int wmain(int argc, wchar_t** argv) {
    return wow::cli::run_cli(argc, argv, "wow_navigation", {&wow::cli::navigation_command});
}
