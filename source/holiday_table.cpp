/**
 * @file holiday_table.cpp
 * @brief 日本の祝日判定
 */
#include "holiday_table.h"
#include <System.DateUtils.hpp>

namespace {
const int SUN = 1, MON = 2;

int DaysInMonth(int year, int month)
{
	if (year<1 || year>9999 || month<1 || month>12) return 0;
	if (month==2) return ((year%4==0 && year%100!=0) || year%400==0) ? 29 : 28;
	return (month==4 || month==6 || month==9 || month==11) ? 30 : 31;
}

int Weekday(int year, int month, int day)
{
	if (day<1 || day>DaysInMonth(year, month)) return 0;
	if (month<3) { --year; month += 12; }
	return ((year + year/4 - year/100 + year/400 + (26*month + 16)/10 + day) % 7) + 1;
}

int NthWeekday(int year, int month, int weekday, int ordinal)
{
	const int first = Weekday(year, month, 1);
	const int day = 1 + (weekday - first + 7) % 7 + 7 * (ordinal - 1);
	return day<=DaysInMonth(year, month) ? day : 0;
}
}

HolidayTable::HolidayTable() : Year(0)
{
}

void HolidayTable::Add(unsigned short month, unsigned short day, const wchar_t *name)
{
	if (!name || month<1 || month>12 || day<1 || day>DaysInMonth(Year, month))
		throw EConvertError(L"祝日の日付または名称が不正です");
	Entries.push_back({month, day, name});
}

void HolidayTable::Initialize(unsigned short year)
{
	if (year<1 || year>9999) throw EConvertError(L"祝日テーブルの年が範囲外です");
	Year = year;
	Entries.clear();
	Add(1, 1, L"元日");
	Add(1, year<2000 ? 15 : NthWeekday(year, 1, MON, 2), L"成人の日");
	Add(2, 11, L"建国記念の日");
	if (year>=2020) Add(2, 23, L"天皇誕生日");
	Add(3, (20843100 + (year - 1980)*242194)/1000000 - (year - 1980)/4, L"春分の日");
	if (year>=1989) Add(4, 29, year<2007 ? L"みどりの日" : L"昭和の日");
	if (year==2019) Add(5, 1, L"即位の日");
	Add(5, 3, L"憲法記念日");
	if (year>=2007) Add(5, 4, L"みどりの日");
	Add(5, 5, L"こどもの日");
	if (year>=1996) Add(7, year<2003 ? 20 : year==2020 ? 23 : year==2021 ? 22 : NthWeekday(year, 7, MON, 3), L"海の日");
	if (year==2020 || year==2021) Add(7, year==2020 ? 24 : 23, L"スポーツの日");
	if (year>=2016) Add(8, year==2020 ? 10 : year==2021 ? 8 : 11, L"山の日");
	Add(9, year<2003 ? 15 : NthWeekday(year, 9, MON, 3), L"敬老の日");
	Add(9, (23248800 + (year - 1980)*242194)/1000000 - (year - 1980)/4, L"秋分の日");
	if (year!=2020 && year!=2021) Add(10, year<2000 ? 10 : NthWeekday(year, 10, MON, 2), year>=2020 ? L"スポーツの日" : L"体育の日");
	if (year==2019) Add(10, 22, L"即位礼正殿の儀");
	Add(11, 3, L"文化の日");
	Add(11, 23, L"勤労感謝の日");
	if (year>=1989 && year<2019) Add(12, 23, L"天皇誕生日");

	for (size_t i=0; i<Entries.size(); ++i) {
		if (Weekday(year, Entries[i].month, Entries[i].day)!=SUN) continue;
		TDateTime date = EncodeDate(year, Entries[i].month, Entries[i].day);
		for (;;) {
			date = IncDay(date, 1);
			unsigned short nextYear, month, day;
			DecodeDate(date, nextYear, month, day);
			if (nextYear!=year) break;
			if (year<2007 || !IsHoliday(year, month, day)) { Add(month, day, L"振替休日"); break; }
		}
	}
	for (size_t i=0; i<Entries.size(); ++i) {
		TDateTime date = IncDay(EncodeDate(year, Entries[i].month, Entries[i].day), 1);
		unsigned short nextYear, month, day;
		DecodeDate(date, nextYear, month, day);
		if (nextYear!=year || IsHoliday(year, month, day) || Weekday(year, month, day)==SUN) continue;
		const unsigned short candidateMonth = month, candidateDay = day;
		date = IncDay(date, 1);
		DecodeDate(date, nextYear, month, day);
		if (nextYear==year && IsHoliday(year, month, day)) Add(candidateMonth, candidateDay, L"国民の休日");
	}
}

bool HolidayTable::IsHoliday(unsigned short year, unsigned short month, unsigned short day, UnicodeString *name)
{
	if (name) *name = EmptyStr;
	if (year<1 || year>9999 || day<1 || day>DaysInMonth(year, month)) return false;
	if (year!=Year) Initialize(year);
	for (const HolidayEntry &entry : Entries) {
		if (entry.month==month && entry.day==day) { if (name) *name = entry.name; return true; }
	}
	return false;
}
