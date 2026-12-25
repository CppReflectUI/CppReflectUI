// An object with one allocation site, which tests/allocation_sites_none.txt does not list
// (ctest allocation_sites_unlisted).
#include <cstddef>
#include <cstdlib>

void* allocation_sites_fixture(std::size_t bytes) { return std::malloc(bytes); }
