#pragma once

#include <fstream>
#include <string>
#include <vector>

std::vector<int> totalpairs(std::vector<std::vector<std::string>>& rows);
std::vector<std::vector<std::string>> forwardpass(std::ifstream& input);
std::vector<std::vector<int>> indiappear(std::vector<std::vector<std::string>>& rows);
bool Regex(std::string text, std::string pattern);
std::vector<std::vector<int>> columns(std::ifstream& input);
std::vector<std::vector<int>> culminat(
    std::vector<std::vector<std::string>>& rows,
    std::vector<std::vector<int>>& column_indices);
