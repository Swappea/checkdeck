// Reading and writing files. No X-Plane in here.
#pragma once
#include <filesystem>
#include <string>
#include <system_error>

std::string slurp(const std::filesystem::path &p);              // empty when it cannot be read
std::string nameOf(const std::filesystem::path &p);             // empty for one of those names that are not text, which Windows allows
std::string shortPath(const std::filesystem::path &root, const std::filesystem::path &p);     // without the root, if it is below it

std::string fileUrl(const std::filesystem::path &p);            // file:///..., for a browser

// Never half a file: written beside it, under a name nobody else gives a file, then put in its place.
std::error_code writeWhole(const std::filesystem::path &to, const std::string &text);
std::filesystem::path freeName(const std::filesystem::path &folder, const std::string &stem);     // "my.txt" in there, or "my_2.txt" when there is one
