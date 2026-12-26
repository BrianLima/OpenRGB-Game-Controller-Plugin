#pragma once
#include <filesystem>
#include "Setup.h"

/// The settings file. Neither call throws; what went wrong is in Problem().
class Store
{
public:
    explicit Store(std::filesystem::path file) : file(std::move(file)) {}
    /// A file that cannot be read is set aside, never overwritten.
    Settings Load();
    bool Save(const Settings& s);
    const std::string& Problem() const { return problem; }

private:
    std::filesystem::path Beside(const char* ending) const;
    std::filesystem::path file;
    std::string problem;
    bool may_save = true;
};
