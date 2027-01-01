/**
 * @file moon_preview.cpp
 * @brief ファイラープレビュー用の月齢・月相描画
 */
#include "moon_preview.h"
#include "moon_images.h"
#include "usr_wic.h"
#include <Vcl.Imaging.pngimage.hpp>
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

// 月視黄経計算から、月齢表示に影響する主要摂動項を使用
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

using BitmapPtr = std::unique_ptr<Graphics::TBitmap>;

// 320px の両画像は半径156px付近から黒地が混ざる。
// リサイズの補間に黒が入らないよう、月面の色を放射状に延長する。
void ExtendMoonEdge(Graphics::TBitmap *bitmap)
{
	const double center = bitmap->Width / 2.0;
	const double limit = center - 6.0;
	for (int y=0; y<bitmap->Height; ++y) {
		BYTE *row = static_cast<BYTE *>(bitmap->ScanLine[y]);
		const double dy = y + 0.5 - center;
		for (int x=0; x<bitmap->Width; ++x) {
			const double dx = x + 0.5 - center;
			const double r2 = dx * dx + dy * dy;
			if (r2<=limit * limit) continue;
			const double scale = (limit - 1.0) / sqrt(r2);
			const int sx = static_cast<int>(center + dx * scale);
			const int sy = static_cast<int>(center + dy * scale);
			const BYTE *src = static_cast<BYTE *>(bitmap->ScanLine[sy]) + sx * 3;
			std::copy_n(src, 3, row + x * 3);
		}
	}
}

BitmapPtr LoadMoonImage(const unsigned char *data, int size)
{
	auto stream = std::make_unique<TMemoryStream>();
	stream->WriteBuffer(data, size);
	stream->Position = 0;
	auto png = std::make_unique<TPngImage>();
	png->LoadFromStream(stream.get());
	auto bitmap = std::make_unique<Graphics::TBitmap>();
	bitmap->Assign(png.get());
	bitmap->PixelFormat = pf24bit;
	ExtendMoonEdge(bitmap.get());
	return bitmap;
}

struct MoonImages {
	BitmapPtr light, dark;
	BitmapPtr scaledLight, scaledDark;
	int scaledSize = 0;

	bool Prepare(int size)
	{
		if (scaledSize==size) return true;
		try {
			if (!light) light = LoadMoonImage(MoonPng::Light, sizeof(MoonPng::Light));
			if (!dark) dark = LoadMoonImage(MoonPng::Dark, sizeof(MoonPng::Dark));
			scaledSize = 0;
			if (!scaledLight) scaledLight = std::make_unique<Graphics::TBitmap>();
			if (!scaledDark) scaledDark = std::make_unique<Graphics::TBitmap>();
			const int mode = size<light->Width ? 3 : 2; // 縮小は Fant、拡大はバイキュービック
			if (!WIC_resize_image(light.get(), scaledLight.get(), 0.0, size, size, mode)
				|| !WIC_resize_image(dark.get(), scaledDark.get(), 0.0, size, size, mode))
				return false;
			scaledSize = size;
			return true;
		}
		catch (const Exception &) {
			return false;
		}
	}
};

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
	static MoonImages images;
	const bool textured = images.Prepare(size);
	const BYTE light[3] = { 224, 224, 224 }, dark[3] = { 48, 48, 48 };
	const COLORREF bg = ColorToRGB(background);
	const BYTE back[3] = { GetBValue(bg), GetGValue(bg), GetRValue(bg) };
	const double radius = size / 2.0, phaseCos = cos(2.0 * M_PI * info.phase);
	const bool waxing = info.phase < 0.5;
	for (int y=0; y<size; ++y) {
		BYTE *row = static_cast<BYTE *>(bitmap->ScanLine[y]);
		const BYTE *day = textured ? static_cast<BYTE *>(images.scaledLight->ScanLine[y]) : nullptr;
		const BYTE *night = textured ? static_cast<BYTE *>(images.scaledDark->ScanLine[y]) : nullptr;
		const double dy = y + 0.5 - radius;
		const double span = sqrt(std::max(0.0, radius * radius - dy * dy));
		// 円周付近だけ縦に8分割し、各区間の横方向の被覆率を平均する。
		constexpr int samples = 8;
		double spans[samples];
		for (int k=0; k<samples; ++k) {
			const double sy = y + (k + 0.5) / samples - radius;
			spans[k] = sqrt(std::max(0.0, radius * radius - sy * sy));
		}
		const double edge = radius + (waxing ? phaseCos : -phaseCos) * span;
		const double narrow = span * (1.0 - fabs(phaseCos));
		const double blur = std::min(narrow, size / 40.0 + narrow / 8.0);
		for (int x=0; x<size; ++x) {
			const double dx = x + 0.5 - radius;
			const double r2 = dx * dx + dy * dy;
			double disk = 0.0, lit = 0.0;
			if (r2<(radius - 1.0) * (radius - 1.0)) {
				disk = 1.0;
				lit = std::max(0.0, std::min(1.0, 0.5 + (waxing ? dx : -dx) - phaseCos * span));
			}
			else if (r2<(radius + 1.0) * (radius + 1.0)) {
				const double x0 = (waxing ? dx : -dx) - 0.5;
				for (double halfWidth : spans) {
					const double right = std::min(x0 + 1.0, halfWidth);
					disk += std::max(0.0, right - std::max(x0, -halfWidth));
					lit += std::max(0.0, right - std::max(x0, phaseCos * halfWidth));
				}
				disk /= samples;
				lit /= samples;
			}
			if (textured && blur>0.5) {
				const double distance = waxing ? x + 0.5 - edge : edge - x - 0.5;
				const double t = std::max(0.0, std::min(1.0, 0.5 + distance / (2.0 * blur)));
				lit = disk * t * t * (3.0 - 2.0 * t);
			}
			const double shadow = std::max(0.0, disk - lit), backCoverage = std::max(0.0, 1.0 - disk);
			for (int channel=0; channel<3; ++channel) {
				const int i = x * 3 + channel;
				row[i] = Blend(textured ? day[i] : light[channel], textured ? night[i] : dark[channel],
					back[channel], lit, shadow, backCoverage);
			}
		}
	}
	canvas->Draw(left, top, bitmap.get());
	canvas->Font->Color = textColor;
	UnicodeString caption;
	caption.sprintf(L"月齢 %.1f / 輝面比 %.1f%%", info.age, info.illuminated * 100.0);
	canvas->TextOut(bounds.Left + (bounds.Width() - canvas->TextWidth(caption)) / 2, top + size + betweenMargin, caption);
}
