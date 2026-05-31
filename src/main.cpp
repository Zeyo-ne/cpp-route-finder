// GCOVR_EXCL_START
#include "lab7/app.h"

#include <clocale>
#include <iostream>
#include <locale>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace {

// консоль на Windows и локаль в целом настраиваем до входа в run_app:
// иначе русские строки могут напечататься некорректно уже в первом prompt/error.
void configure_console() {
    std::setlocale(LC_ALL, "");

    try {
        std::locale::global(std::locale(""));
        std::cin.imbue(std::locale());
        std::cout.imbue(std::locale());
        std::cerr.imbue(std::locale());
    } catch (...) {
    }

#if defined(_WIN32)
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
}

}  // namespace

int main(int argc, char** argv) {
    configure_console();
    return lab7::run_app(argc, argv, std::cin, std::cout, std::cerr);
}
// GCOVR_EXCL_STOP
