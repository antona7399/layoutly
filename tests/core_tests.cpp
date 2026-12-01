#include "../core/corrector.h"
#include "../core/c_api.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <unistd.h>

namespace {

void expect(const std::string &input, const std::string &expected) {
    const auto actual = layoutly::correctWord(input);
    if (actual != expected) {
        std::cerr << "Expected \"" << expected << "\" from \"" << input
                  << "\", got \"" << actual << "\"\n";
        std::exit(EXIT_FAILURE);
    }
}

}

int main() {
    expect("ghbdtn", "привет");
    expect("GHBDTN", "ПРИВЕТ");
    expect("руддщ", "hello");
    expect("hello", "hello");
    expect("привет", "привет");
    expect("xyzq", "xyzq");
    expect("", "");

    const auto configDir = std::filesystem::temp_directory_path() /
                           ("layoutly-test-" + std::to_string(getpid()));
    std::filesystem::remove_all(configDir);
    setenv("XDG_CONFIG_HOME", configDir.c_str(), 1);
    if (!layoutly_is_enabled() || !layoutly_set_enabled(0) ||
        layoutly_is_enabled() || !layoutly_set_enabled(1) ||
        !layoutly_is_enabled()) {
        std::cerr << "Settings API failed.\n";
        std::filesystem::remove_all(configDir);
        return EXIT_FAILURE;
    }
    std::filesystem::remove_all(configDir);

    std::cout << "All correction tests passed.\n";
}
