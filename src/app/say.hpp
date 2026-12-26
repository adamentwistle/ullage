// What is said about a job, in words.
#pragma once
#include <string>
#include "../watch.hpp"
namespace ullage {
std::string title(const Job &j);                         // what is being poured
std::string status(const Job &j, double sinceEnd = 0);   // how it is going
std::string source(const Job &j);                        // which command, and where
std::string fullness(double level);
std::string shorten(const std::string &s, size_t most);  // keeps both ends
}
