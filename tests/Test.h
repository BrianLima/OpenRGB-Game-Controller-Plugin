#pragma once
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

/// A very small test runner: TEST(Name) { ... CHECK(...); EQUAL(expected, actual); }
struct Tests
{
    struct One { std::string name; std::function<void()> run; };
    static std::vector<One>& All() { static std::vector<One> all; return all; }
    static int& Failures() { static int n = 0; return n; }
    Tests(const char* name, std::function<void()> run) { All().push_back({ name, run }); }
    static void Fail(const char* file, int line, const std::string& what) { Failures()++; std::cout << "    " << file << ":" << line << ": " << what << "\n"; }
};
#define TEST(name) static void name(); static Tests test_##name(#name, name); static void name()
#define CHECK(what) do { if(!(what)) Tests::Fail(__FILE__, __LINE__, #what); } while(0)
#define EQUAL(expected, actual) do { auto e_ = (expected); auto a_ = (actual); if(!(e_ == a_)) { std::ostringstream s_; s_ << #actual << " is " << a_ << ", not " << e_; Tests::Fail(__FILE__, __LINE__, s_.str()); } } while(0)
#define NEAR_TO(expected, actual, by) do { double e_ = (expected), a_ = (actual); if(a_ < e_ - (by) || a_ > e_ + (by)) { std::ostringstream s_; s_ << #actual << " is " << a_ << ", not about " << e_; Tests::Fail(__FILE__, __LINE__, s_.str()); } } while(0)
