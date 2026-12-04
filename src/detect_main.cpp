#include "scenes/colors/command.hpp"
#include "scenes/detection/command.hpp"
#include "scenes/mining/command.hpp"
#include "scenes/navigation/command.hpp"

int wmain(int argc, wchar_t** argv) {
    using namespace wow::cli;
    return run_cli(argc, argv, "wow_detect", {&detection_command, &mining_command, &colors_command, &navigation_command},
                   &detection_command);
}
