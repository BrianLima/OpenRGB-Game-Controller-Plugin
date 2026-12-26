#include "Store.h"
#include <fstream>
#include <iterator>
namespace fs = std::filesystem;

fs::path Store::Beside(const char* ending) const { fs::path p = file; p += ending; return p; }

Settings Store::Load()
{
    problem.clear();
    may_save = true;
    std::error_code e;
    if(!fs::exists(file, e) && !e) return {};
    try
    {
        std::ifstream f(file, std::ios::binary);
        if(!f) throw std::runtime_error("it could not be opened");
        std::string text{ std::istreambuf_iterator<char>(f), {} };
        if(f.bad()) throw std::runtime_error("it could not be read");
        f.close();
        Settings s = FromJson(text);
        auto version = nlohmann::json::parse(text).value("version", nlohmann::json());
        if(version.is_number() && version.get<double>() > Settings::Version) fs::copy_file(file, Beside(".newer"), fs::copy_options::overwrite_existing);
        return s;
    }
    catch(const std::exception& x)
    {
        problem = std::string("The saved setups could not be read: ") + x.what() + ".";
        fs::path aside = Beside(".bad");
        for(int n = 2; fs::exists(aside, e); n++) aside = Beside((".bad" + std::to_string(n)).c_str());
        fs::rename(file, aside, e);
        if(e) { may_save = false; problem += " Nothing will be saved until OpenRGB is started again."; }
        else problem += " The file was kept as " + aside.filename().u8string() + ".";
        return {};
    }
}

bool Store::Save(const Settings& s)
{
    if(!may_save) return false;
    std::error_code e;
    fs::path next = Beside(".new");
    fs::create_directories(file.parent_path(), e);
    bool written = false;
    {
        std::ofstream f(next, std::ios::binary | std::ios::trunc);
        if(f) { f << ToJson(s); f.flush(); written = f.good(); }
    }
    if(written) { fs::rename(next, file, e); written = !e; }
    problem = written ? "" : "The setups could not be saved.";
    return written;
}
