/**
 * @file holiday_table.h
 * @brief 日本の祝日判定
 */
#ifndef HolidayTableH
#define HolidayTableH

#include <vcl.h>
#include <vector>

struct HolidayEntry {
	unsigned short month;
	unsigned short day;
	UnicodeString name;
};

class HolidayTable {
private:
	unsigned short Year;
	std::vector<HolidayEntry> Entries;
	void Add(unsigned short month, unsigned short day, const wchar_t *name);

public:
	HolidayTable();
	void Initialize(unsigned short year);
	bool IsHoliday(unsigned short year, unsigned short month, unsigned short day,
		UnicodeString *name = nullptr);
};

#endif
