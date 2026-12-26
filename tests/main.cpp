#include "Test.h"
#include <QApplication>

int Shots(const std::string& folder, bool dark);

/// Runs every test, or those whose name contains the first argument, or with "2/4" the second of four equal parts.
int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    if(argc > 2 && std::string(argv[1]) == "shots") { return Shots(argv[2], argc > 3); }
    int bad = 0, run = 0, part = 1, parts = 1, number = 0;
    std::string only = argc > 1 ? argv[1] : "";
    if(only.find('/') != std::string::npos) { part = std::stoi(only); parts = std::stoi(only.substr(only.find('/') + 1)); only = ""; }
    for(auto& t : Tests::All())
    {
        if(t.name.find(only) == std::string::npos || number++ % parts != part - 1) continue;
        int before = Tests::Failures();
        try { t.run(); } catch(const std::exception& e) { Tests::Fail(t.name.c_str(), 0, e.what()); }
        run++;
        if(Tests::Failures() != before) { bad++; std::cout << "FAILED " << t.name << "\n"; }
    }
    std::cout << run - bad << " passed, " << bad << " failed\n";
    return bad || !run ? 1 : 0;
}
