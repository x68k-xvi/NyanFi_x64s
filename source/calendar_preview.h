/**
 * @file calendar_preview.h
 * @brief ファイラープレビュー用の月間カレンダー描画
 */
#ifndef CalendarPreviewH
#define CalendarPreviewH

#include <vcl.h>

void DrawCalendarPreview(TCanvas *canvas, const TRect &bounds, TDateTime dateTime,
	TColor background, TColor textColor, TStrings *memos);
bool CalendarPreviewDateAt(TCanvas *canvas, const TRect &bounds, TDateTime month, int x, int y, TDateTime &date);

#endif
