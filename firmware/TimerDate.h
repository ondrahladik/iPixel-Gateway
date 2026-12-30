#pragma once
#include <ctime>
#include <cstring>

// ISO local date, with Gregorian calendar validation.
inline bool parseTimerDate(const char* date, std::tm& result) {
    if (!date || strlen(date) != 10 || date[4] != '-' || date[7] != '-') return false;
    for (int i = 0; i < 10; ++i)
        if (i != 4 && i != 7 && (date[i] < '0' || date[i] > '9')) return false;
    const int year = (date[0]-'0')*1000 + (date[1]-'0')*100 + (date[2]-'0')*10 + date[3]-'0';
    const int month = (date[5]-'0')*10 + date[6]-'0';
    const int day = (date[8]-'0')*10 + date[9]-'0';
    if (year < 1970 || year > 2099 || month < 1 || month > 12) return false;
    const int days[] = {31, 28 + (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)), 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (day < 1 || day > days[month-1]) return false;
    result = {};
    result.tm_year = year - 1900; result.tm_mon = month - 1; result.tm_mday = day; result.tm_isdst = -1;
    return true;
}
