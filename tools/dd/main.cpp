// dd: the metadomain on driftcore (DS-598): `dd read` writes a domain's dd-ir/0 document, `dd check` runs the engine
// on a domain and its instances (drift::dd::Commands).
#include <iostream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"

int main(int argc, char** argv) { return drift::dd::Commands::run(std::vector<std::string>(argv + 1, argv + argc), std::cout, std::cerr); }
