/**
 * @file moon_preview.h
 * @brief ファイラープレビュー用の月齢・月相描画
 */
#ifndef MoonPreviewH
#define MoonPreviewH

#include <vcl.h>

struct MoonPreviewInfo {
	TDateTime dateTime;
	double age;
	double phase;
	double illuminated;
};

bool GetMoonPreviewInfo(TDateTime dateTime, MoonPreviewInfo &info);
void DrawMoonPreview(TCanvas *canvas, const TRect &bounds,
	const MoonPreviewInfo &info, TColor background, TColor textColor);

#endif
