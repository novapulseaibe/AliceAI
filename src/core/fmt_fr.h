#pragma once
#include <ctime>
#include <string>

// "02 DÉC": local day and short French month, in the POSIX timezone string `tz`.
std::string dateFr(time_t t, const char* tz);
