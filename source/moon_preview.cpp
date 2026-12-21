/**
 * @file moon_preview.cpp
 * @brief ファイラープレビュー用の月齢・月相描画
 */
#include "moon_preview.h"
#include <algorithm>
#include <memory>
#include <math.h>

namespace {
const long double DEG = M_PI / 180.0L;

long double NormalizeDegrees(long double value)
{
	value = fmodl(value, 360.0L);
	return value<0.0L ? value + 360.0L : value;
}

long double CalcMjd(int year, int month, int day)
{
	if (month<=2) { --year; month += 12; }
	return floorl(365.25L * year) + floorl(year / 400.0L) - floorl(year / 100.0L)
		+ floorl(30.59L * (month - 2)) + day - 678912.0L;
}

// MoonMemo の月視黄経計算から、月齢表示に影響する主要摂動項を使用する。
long double CalcMoonLongitude(long double mjd)
{
	const long double t = (mjd - 51544.5L + 0.00074074L) / 36525.0L;
	long double value = 218.3166L + 481267.8811L * t - 0.0015L * t * t;
	value += 6.2888L * cosl(( 477198.868L * t +  44.963L) * DEG);
	value += 1.2740L * cosl(( 413335.350L * t +  10.740L) * DEG);
	value += 0.6583L * cosl(( 890534.220L * t + 145.700L) * DEG);
	value += 0.2136L * cosl(( 954397.740L * t + 179.930L) * DEG);
	value += 0.1851L * cosl((  35999.050L * t +  87.530L) * DEG);
	value += 0.1144L * cosl(( 966404.000L * t + 276.500L) * DEG);
	value += 0.0588L * cosl((  63863.500L * t + 276.500L) * DEG);
	value += 0.0571L * cosl(( 377336.300L * t +  10.740L) * DEG);
	value += 0.0533L * cosl((1367733.100L * t + 280.700L) * DEG);
	value += 0.0458L * cosl(( 954397.740L * t + 179.930L) * DEG);
	value += 0.0409L * cosl(( 441199.800L * t +  47.400L) * DEG);
	value += 0.0347L * cosl(( 445267.100L * t +  27.900L) * DEG);
	value += 0.0304L * cosl(( 513197.900L * t + 275.000L) * DEG);
	value += 0.0154L * cosl((  75870.000L * t + 124.000L) * DEG);
	value += 0.0125L * cosl((1443603.000L * t +  29.000L) * DEG);
	value += 0.0110L * cosl(( 489205.000L * t + 142.000L) * DEG);
	return NormalizeDegrees(value);
}

long double CalcSunLongitude(long double mjd)
{
	const long double t = (mjd - 51544.5L + 0.00074074L) / 365.25L;
	long double value = 280.4603L + 360.00769L * t;
	value += (1.9146L - 0.00005L * t) * sinl((359.991L * t + 357.538L) * DEG);
	value += 0.0200L * sinl((719.981L * t + 355.050L) * DEG);
	value += 0.0048L * sinl(( 19.341L * t + 234.950L) * DEG);
	return NormalizeDegrees(value);
}

double CalcMoonAge(long double mjd)
{
	long double newMoon = mjd;
	for (int attempt=0; attempt<32; ++attempt) {
		long double delta = 0.0L;
		for (int i=0; i<10; ++i) {
			delta = CalcMoonLongitude(newMoon) - CalcSunLongitude(newMoon);
			if (fabsl(delta)<=0.05L) break;
			if (delta < -180.0L) delta += 360.0L;
			else if (delta > 180.0L) delta -= 360.0L;
			newMoon -= delta / 12.1818L;
		}
		const double age = static_cast<double>(mjd - newMoon);
		if (age>=0.0 && age<30.0) return age;
		newMoon -= (age<0.0 ? delta + 360.0L : delta - 360.0L) / 12.1818L;
	}
	return 0.0;
}

BYTE Blend(BYTE light, BYTE dark, BYTE background, double lit, double shadow, double back)
{
	return static_cast<BYTE>(light * lit + dark * shadow + background * back + 0.5);
}
}

bool GetMoonPreviewInfo(TDateTime dateTime, MoonPreviewInfo &info)
{
	unsigned short year, month, day, hour, minute, second, millisecond;
	DecodeDate(dateTime, year, month, day);
	DecodeTime(dateTime, hour, minute, second, millisecond);
	const long double mjd = CalcMjd(year, month, day) + hour / 24.0L
		+ minute / 1440.0L + second / 86400.0L - 0.375L; // JST
	long double difference = CalcMoonLongitude(mjd) - CalcSunLongitude(mjd);
	if (difference<0.0L) difference += 360.0L;
	info.dateTime = dateTime;
	info.phase = static_cast<double>(difference / 360.0L);
	info.age = CalcMoonAge(mjd);
	info.illuminated = (1.0 - cos(2.0 * M_PI * info.phase)) / 2.0;
	return true;
}

void DrawMoonPreview(TCanvas *canvas, const TRect &bounds,
	const MoonPreviewInfo &info, TColor background, TColor textColor)
{
	if (!canvas || bounds.Width()<=0 || bounds.Height()<=0) return;
	canvas->Brush->Color = background;
	canvas->FillRect(bounds);
	const int sideMargin = 8, topMargin = 14, betweenMargin = 10, bottomMargin = 10;
	const int textHeight = canvas->TextHeight(L"月齢 00.0 / 輝面比 000.0%");
	const int size = std::max(16, std::min(bounds.Width() - sideMargin * 2,
		bounds.Height() - topMargin - betweenMargin - textHeight - bottomMargin));
	const int left = bounds.Left + (bounds.Width() - size) / 2;
	const int top = bounds.Top + topMargin;
	auto bitmap = std::make_unique<Graphics::TBitmap>();
	bitmap->PixelFormat = pf24bit;
	bitmap->SetSize(size, size);
	const BYTE light[3] = { 224, 224, 224 }, dark[3] = { 48, 48, 48 };
	const COLORREF bg = ColorToRGB(background);
	const BYTE back[3] = { GetBValue(bg), GetGValue(bg), GetRValue(bg) };
	const double radius = size / 2.0, phaseCos = cos(2.0 * M_PI * info.phase);
	const bool waxing = info.phase < 0.5;
	for (int y=0; y<size; ++y) {
		BYTE *row = static_cast<BYTE *>(bitmap->ScanLine[size - 1 - y]);
		const double span = sqrt(std::max(0.0, radius * radius - (y + 0.5 - radius) * (y + 0.5 - radius)));
		const double diskLeft = radius - span, diskRight = radius + span;
		const double lightLeft = waxing ? radius + phaseCos * span : diskLeft;
		const double lightRight = waxing ? diskRight : radius - phaseCos * span;
		for (int x=0; x<size; ++x) {
			const double disk = std::max(0.0, std::min(diskRight, x + 1.0) - std::max(diskLeft, static_cast<double>(x)));
			const double lit = std::max(0.0, std::min(lightRight, x + 1.0) - std::max(lightLeft, static_cast<double>(x)));
			const double shadow = std::max(0.0, disk - lit), backCoverage = std::max(0.0, 1.0 - disk);
			for (int channel=0; channel<3; ++channel) row[x * 3 + channel] = Blend(light[channel], dark[channel], back[channel], lit, shadow, backCoverage);
		}
	}
	canvas->Draw(left, top, bitmap.get());
	canvas->Font->Color = textColor;
	UnicodeString caption;
	caption.sprintf(L"月齢 %.1f / 輝面比 %.1f%%", info.age, info.illuminated * 100.0);
	canvas->TextOut(bounds.Left + (bounds.Width() - canvas->TextWidth(caption)) / 2, top + size + betweenMargin, caption);
}
