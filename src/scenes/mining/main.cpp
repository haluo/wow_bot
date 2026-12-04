#include "scenes/mining/command.hpp"

int wmain(int argc, wchar_t** argv) {
    return wow::cli::run_cli(argc, argv, "wow_mining", {&wow::cli::mining_command});
}
