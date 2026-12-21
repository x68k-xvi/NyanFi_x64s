/**
 * @file calendar_preview.cpp
 * @brief ファイラープレビュー用の月間カレンダー描画
 */
#include "calendar_preview.h"
#include "holiday_table.h"
#include <algorithm>
#include <memory>

namespace {
int DaysInMonth(int year, int month)
{
	if (month==2) return ((year%4==0 && year%100!=0) || year%400==0) ? 29 : 28;
	return (month==4 || month==6 || month==9 || month==11) ? 30 : 31;
}

int SundayFirstWeekday(int year, int month, int day)
{
	if (month<3) { --year; month += 12; }
	return (year + year/4 - year/100 + year/400 + (26*month + 16)/10 + day) % 7;
}

TColor CalendarColor(bool dark, int weekday, bool holiday, TColor normal, bool muted = false)
{
	if (muted) {
		if (holiday || weekday==0) return static_cast<TColor>(dark ? RGB(180, 105, 105) : RGB(155, 95, 95));
		if (weekday==6) return static_cast<TColor>(dark ? RGB(105, 140, 185) : RGB(90, 110, 150));
		return static_cast<TColor>(dark ? RGB(145, 145, 145) : RGB(135, 135, 135));
	}
	if (holiday || weekday==0) return static_cast<TColor>(dark ? RGB(255, 120, 120) : RGB(190, 0, 0));
	if (weekday==6) return static_cast<TColor>(dark ? RGB(125, 175, 255) : RGB(0, 75, 185));
	return normal;
}
}

void DrawCalendarPreview(TCanvas *canvas, const TRect &bounds, TDateTime dateTime,
	TColor background, TColor textColor)
{
	if (!canvas || bounds.Width()<56 || bounds.Height()<48) return;
	unsigned short year, month, day;
	DecodeDate(dateTime, year, month, day);
	unsigned short todayYear, todayMonth, todayDay;
	DecodeDate(Date(), todayYear, todayMonth, todayDay);
	const COLORREF back = ColorToRGB(background);
	const bool dark = (GetRValue(back)*299 + GetGValue(back)*587 + GetBValue(back)*114) / 1000 < 128;
	auto savedFont = std::make_unique<TFont>();
	savedFont->Assign(canvas->Font);
	canvas->Brush->Color = background;
	canvas->FillRect(bounds);
	canvas->Brush->Style = bsClear;
	canvas->Font->Color = textColor;
	// 日本語と数字で代替フォントが分かれると、同じポイント数でも見かけの
	// 大きさが揃わないため、カレンダーでは両方を収録するフォントを使う。
	canvas->Font->Name = L"ＭＳ ゴシック";
	canvas->Font->Size = std::max(6, std::min(10, bounds.Height()/13));
	UnicodeString title;
	title.sprintf(L"%u年%u月", year, month);
	if (year==todayYear && month==todayMonth) title += L"（今月）";
	else {
		unsigned short adjacentYear, adjacentMonth, adjacentDay;
		DecodeDate(IncMonth(Date(), 1), adjacentYear, adjacentMonth, adjacentDay);
		if (year==adjacentYear && month==adjacentMonth) title += L"（翌月）";
		DecodeDate(IncMonth(Date(), -1), adjacentYear, adjacentMonth, adjacentDay);
		if (year==adjacentYear && month==adjacentMonth) title += L"（前月）";
	}
	const int titleHeight = canvas->TextHeight(title);
	canvas->TextOut(bounds.Left + (bounds.Width()-canvas->TextWidth(title))/2, bounds.Top + 2, title);
	const int weekTop = bounds.Top + titleHeight + 8;
	const int weekdayHeight = canvas->TextHeight(L"日");
	const int gridTop = weekTop + weekdayHeight + 2;
	const int cellWidth = std::max(1, bounds.Width()/7);
	const int cellHeight = std::max(1, static_cast<int>((bounds.Bottom - gridTop - 2)/6));
	const wchar_t *weekdays[] = {L"日", L"月", L"火", L"水", L"木", L"金", L"土"};
	for (int weekday=0; weekday<7; ++weekday) {
		canvas->Font->Color = CalendarColor(dark, weekday, false, textColor);
		const int x = bounds.Left + weekday*cellWidth + (cellWidth-canvas->TextWidth(weekdays[weekday]))/2;
		canvas->TextOut(x, weekTop, weekdays[weekday]);
	}
	HolidayTable holidays;
	holidays.Initialize(year);
	const int firstWeekday = SundayFirstWeekday(year, month, 1);
	const int days = DaysInMonth(year, month);
	int previousYear = year, previousMonth = month-1;
	if (previousMonth==0) { previousMonth=12; --previousYear; }
	int nextYear = year, nextMonth = month+1;
	if (nextMonth==13) { nextMonth=1; ++nextYear; }
	const int previousDays = DaysInMonth(previousYear, previousMonth);
	for (int index=0; index<42; ++index) {
		const int weekday = index % 7, week = index / 7;
		const TRect cell = Rect(bounds.Left + weekday*cellWidth, gridTop + week*cellHeight,
			bounds.Left + (weekday+1)*cellWidth, gridTop + (week+1)*cellHeight);
		const int calendarDay = index - firstWeekday + 1;
		int displayedYear = year, displayedMonth = month, displayedDay = calendarDay;
		bool inTargetMonth = true;
		if (calendarDay<1) {
			displayedYear = previousYear;
			displayedMonth = previousMonth;
			displayedDay = previousDays + calendarDay;
			inTargetMonth = false;
		} else if (calendarDay>days) {
			displayedYear = nextYear;
			displayedMonth = nextMonth;
			displayedDay = calendarDay - days;
			inTargetMonth = false;
		}
		const bool holiday = holidays.IsHoliday(displayedYear, displayedMonth, displayedDay, nullptr);
		if (displayedYear==todayYear && displayedMonth==todayMonth && displayedDay==todayDay) {
			canvas->Brush->Style = bsSolid;
			canvas->Brush->Color = dark ? static_cast<TColor>(RGB(70, 85, 105)) : static_cast<TColor>(RGB(220, 232, 248));
			canvas->FillRect(cell);
			canvas->Brush->Style = bsClear;
		}
		canvas->Font->Color = CalendarColor(dark, weekday, holiday, textColor, !inTargetMonth);
		const UnicodeString label = IntToStr(displayedDay);
		canvas->TextOut(cell.Left + (cell.Width()-canvas->TextWidth(label))/2,
			cell.Top + std::max(0, (cell.Height()-canvas->TextHeight(label))/2), label);
	}
	canvas->Font->Assign(savedFont.get());
}
