#include "TestFramework.h"

int main(int argc, char* argv[]) {
    std::string filter = (argc > 1) ? argv[1] : "";
    return TestRegistry::instance().run(filter);
}