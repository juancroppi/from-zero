#include "ui/main_window.h"
#include "project/project.h"

int main(int argc, char **argv) {
    argv = z8_utf8_args(&argc, argv);
    return main_window_run(argc, argv);
}
