#include "app.hpp"

#include <iostream>
#include <cstdlib>
#include <exception>

int main(int argc, char** argv) {
    try {
        App app(argc, argv);
        app.run();
        return EXIT_SUCCESS;
    } catch (const std::exception& e) {
        std::cerr << "[ERROR] " << e.what() << '\n';
        return EXIT_FAILURE;
    } catch (...) {
        std::cerr << "[ERROR] Unknown error\n";
        return EXIT_FAILURE;
    }
}
