#include "scenes/detection/command.hpp"

int wmain(int argc, wchar_t** argv) {
    return wow::cli::run_cli(argc, argv, "wow_detection", {&wow::cli::detection_command});
}
