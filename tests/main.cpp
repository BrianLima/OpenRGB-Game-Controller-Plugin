#include "Test.h"
#include <cstring>

/// Runs every test, or those whose name contains the first argument.
int main(int argc, char** argv)
{
    int bad = 0, run = 0;
    for(auto& t : Tests::All())
    {
        if(argc > 1 && !std::strstr(t.name.c_str(), argv[1])) continue;
        int before = Tests::Failures();
        try { t.run(); } catch(const std::exception& e) { Tests::Fail(t.name.c_str(), 0, e.what()); }
        run++;
        if(Tests::Failures() != before) { bad++; std::cout << "FAILED " << t.name << "\n"; }
    }
    std::cout << run - bad << " passed, " << bad << " failed\n";
    return bad || !run ? 1 : 0;
}
