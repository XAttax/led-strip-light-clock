#pragma once

#include <string>

namespace urlform {

// Value of `key` in an "application/x-www-form-urlencoded" body, decoded. Empty when absent.
std::string value(const std::string& body, const std::string& key);

}  // namespace urlform
