//----------------------------------------------------------------------//
// NyanFi - CSV/TSV項目のグラフ
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "Global.h"
#include "TxtViewer.h"
#include "GraphFrm.h"
#include "csv_calc_stats.h"

#pragma package(smart_init)
#pragma resource "*.dfm"
TGraphForm *GraphForm;

namespace {
UnicodeString GraphNumber(long double value, int precision = 8)
{
	return UnicodeString(CsvCalcStats::FormatNumber(value, precision).c_str());
}

// 長い項目名や狭いウィンドウでも、文字が描画領域からはみ出さないようにする。
void GraphText(TCanvas *canvas, const UnicodeString &text, TRect rect, UINT alignment = DT_LEFT)
{
	::DrawTextW(canvas->Handle, text.c_str(), text.Length(), &rect,
		DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX | alignment);
}
}

//---------------------------------------------------------------------------
__fastcall TGraphForm::TGraphForm(TComponent* Owner)
	: TForm(Owner), MinItemValue(0), MaxItemValue(0), AveItemValue(0),
	  FirstRow(0), LastRow(0), HoverIndex(-1), SelectedIndex(-1),
	  PlotRect(0, 0, 0, 0), DataList(nullptr), CsvCol(-1), TopIsHeader(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TGraphForm::FormCreate(TObject *Sender)
{
	CsvCol = -1;
	DataList = NULL;
}
//---------------------------------------------------------------------------
void __fastcall TGraphForm::ClearValues()
{
	Values.clear();
	HoverIndex = SelectedIndex = -1;
	PlotRect = TRect(0, 0, 0, 0);
}
//---------------------------------------------------------------------------
void __fastcall TGraphForm::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);
	ShowMaxAction->Checked = IniFile->ReadBoolGen(L"GraphShowMax", true);
	ShowAveAction->Checked = IniFile->ReadBoolGen(L"GraphShowAve", true);
	ShowMinAction->Checked = IniFile->ReadBoolGen(L"GraphShowMin", true);
	IncludeZeroAction->Checked = IniFile->ReadBoolGen(L"GraphIncludeZero", false);
	ClearValues();
	MinItemValue = MaxItemValue = AveItemValue = 0;
	RangeText = CountText = EmptyStr;

	try {
		const int line_count = DataList? DataList->Count : 0;
		FirstRow = (TopIsHeader && line_count>0)? 1 : 0;
		LastRow = line_count-1;
		const int row_count = line_count-FirstRow;
		const bool viewer_data = TxtViewer && DataList==TxtViewer->TxtBufList.get();
		UnicodeString top = line_count>0? DataList->Strings[0] : EmptyStr;
		const bool is_csv = viewer_data? !TxtViewer->isTSV : !ContainsStr(top, L"\t");
		if (CsvCol<0) CsvCol = 0;
		UnicodeString name;
		if (TopIsHeader && line_count>0)
			name = is_csv? get_csv_item(top, CsvCol) : get_tsv_item(top, CsvCol);
		if (name.IsEmpty()) name.sprintf(L"項目%d", CsvCol+1);
		Caption = UnicodeString(is_csv? L"CSV" : L"TSV") + L"項目のグラフ - [" + name + L"]";

		int empty_count = 0, missing_count = 0, invalid_count = 0;
		std::vector<long double> numbers;
		Values.reserve(row_count);
		numbers.reserve(row_count);
		for (int row=FirstRow; row<line_count; ++row) {
			UnicodeString line = DataList->Strings[row];
			if (Trim(line).IsEmpty()) { ++empty_count; continue; }
			TStringDynArray fields = is_csv? get_csv_array(line, CsvCol+1) : split_strings_tab(line);
			if (CsvCol>=fields.Length) { ++missing_count; continue; }
			UnicodeString field = Trim(fields[CsvCol]);
			if (field.IsEmpty()) { ++empty_count; continue; }
			long double value;
			if (!CsvCalcStats::ParseNumber(std::wstring(field.c_str(), field.Length()), value)) {
				++invalid_count;
				continue;
			}
			Values.push_back({row, value});
			numbers.push_back(value);
		}
		if (!numbers.empty()) {
			auto summary = CsvCalcStats::Calculate(numbers);
			MinItemValue = summary.minimum;
			MaxItemValue = summary.maximum;
			AveItemValue = summary.mean;
		}
		RangeText.sprintf(L"列%d / 読み込み済み %d～%d 行 / 先頭行%s", CsvCol+1,
			FirstRow+1, line_count, TopIsHeader? L"は項目名" : L"も対象");
		if (row_count==0) RangeText.sprintf(L"列%d / 対象行なし", CsvCol+1);
		if (viewer_data && TxtViewer->isLimited) RangeText = L"【読み込み制限あり】 " + RangeText;
		CountText.sprintf(L"対象%d / 有効%d / 除外%d（空欄・空行%d / 列なし%d / 数値以外%d）",
			row_count, static_cast<int>(Values.size()), row_count-static_cast<int>(Values.size()),
			empty_count, missing_count, invalid_count);
		PaintBox1->Invalidate();
	}
	catch (const Exception &e) {
		msgbox_ERR(L"CSV/TSV項目のグラフを作成できませんでした。\r\n" + e.Message);
		::PostMessage(Handle, WM_CLOSE, 0, 0);
	}
	catch (...) {
		msgbox_ERR(L"CSV/TSV項目のグラフを作成できませんでした。");
		::PostMessage(Handle, WM_CLOSE, 0, 0);
	}
}
//---------------------------------------------------------------------------
void __fastcall TGraphForm::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);
	IniFile->WriteBoolGen(L"GraphShowMax", ShowMaxAction);
	IniFile->WriteBoolGen(L"GraphShowAve", ShowAveAction);
	IniFile->WriteBoolGen(L"GraphShowMin", ShowMinAction);
	IniFile->WriteBoolGen(L"GraphIncludeZero", IncludeZeroAction);
	ClearValues();
	CsvCol = -1;
	DataList = NULL;
}
//---------------------------------------------------------------------------
void __fastcall TGraphForm::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_TV) L"#CsvGraph");
}
//---------------------------------------------------------------------------
int __fastcall TGraphForm::PointX(int row)
{
	long double f = CsvGraphScale::Fraction(row, FirstRow, LastRow);
	return PlotRect.Left + static_cast<int>(std::round(PlotRect.Width()*f));
}
//---------------------------------------------------------------------------
int __fastcall TGraphForm::PointY(long double value)
{
	long double f = CsvGraphScale::Fraction(value, ValueAxis.lower, ValueAxis.upper);
	return PlotRect.Bottom - static_cast<int>(std::round(PlotRect.Height()*f));
}
//---------------------------------------------------------------------------
void __fastcall TGraphForm::DrawGraph(TCanvas *canvas, int width, int height)
{
	canvas->Brush->Style = bsSolid;
	canvas->Brush->Color = col_GrBack;
	canvas->FillRect(TRect(0, 0, width, height));
	AssignScaledFont(canvas->Font, ListFont, this, 9, col_GrText);
	canvas->Brush->Style = bsClear;
	const int pad = SCALED_THIS(8);
	const int line_height = canvas->TextHeight(L"0") + SCALED_THIS(6);
	int top = pad;
	GraphText(canvas, RangeText, TRect(pad, top, width-pad, top+line_height));
	top += line_height;
	GraphText(canvas, CountText, TRect(pad, top, width-pad, top+line_height));
	top += line_height;

	// 凡例は必要に応じて折り返す。値が同じ場合は一つにまとめる。
	struct Reference { long double value; UnicodeString name; TPenStyle style; };
	std::vector<Reference> references;
	if (!Values.empty()) {
		if (MinItemValue==MaxItemValue) {
			if (ShowMaxAction->Checked || ShowAveAction->Checked || ShowMinAction->Checked)
				references.push_back({MinItemValue, L"一定値", psDash});
		}
		else {
			if (ShowMaxAction->Checked) references.push_back({MaxItemValue, L"最大", psDash});
			if (ShowAveAction->Checked) references.push_back({AveItemValue, L"平均", psDashDot});
			if (ShowMinAction->Checked) references.push_back({MinItemValue, L"最小", psDot});
		}
	}
	int legend_x = pad;
	for (const auto &reference : references) {
		UnicodeString label = reference.name + L"=" + GraphNumber(reference.value);
		int label_width = canvas->TextWidth(label) + SCALED_THIS(36);
		if (legend_x>pad && legend_x+label_width>width-pad) {
			top += line_height;
			legend_x = pad;
		}
		canvas->Pen->Color = col_GrText;
		canvas->Pen->Style = reference.style;
		canvas->Pen->Width = 1;
		canvas->MoveTo(legend_x, top+line_height/2);
		canvas->LineTo(legend_x+SCALED_THIS(20), top+line_height/2);
		GraphText(canvas, label, TRect(legend_x+SCALED_THIS(24), top,
			(std::min)(width-pad, legend_x+label_width), top+line_height));
		legend_x += label_width;
	}
	if (!references.empty()) top += line_height;
	const int footer_y = height-line_height-pad;
	PlotRect = TRect(0, 0, 0, 0);
	if (Values.empty()) {
		GraphText(canvas, L"有効な数値がありません。上部の除外件数を確認してください。",
			TRect(pad, top, width-pad, footer_y), DT_CENTER);
		return;
	}

	int plot_top = top+line_height/2;
	int plot_bottom = footer_y-2*line_height;
	ValueAxis = CsvGraphScale::MakeAxis(MinItemValue, MaxItemValue, IncludeZeroAction->Checked,
		(std::max)(2, (plot_bottom-plot_top)/SCALED_THIS(48)));
	const auto labels = CsvCalcStats::FormatBoundaries(ValueAxis.ticks);
	int label_width = 0;
	for (const auto &label : labels) label_width = (std::max)(label_width, canvas->TextWidth(label.c_str()));
	int left = (std::min)(width/2, label_width+2*pad);
	PlotRect = TRect(left, plot_top, width-2*pad, plot_bottom);
	if (PlotRect.Width()<SCALED_THIS(40) || PlotRect.Height()<SCALED_THIS(30)) {
		PlotRect = TRect(0, 0, 0, 0);
		GraphText(canvas, L"ウィンドウを広げるとグラフを表示できます。",
			TRect(pad, top, width-pad, footer_y), DT_CENTER);
		return;
	}

	// 縦軸は読みやすい間隔の目盛りを使い、ゼロは実線で区別する。
	canvas->Pen->Width = 1;
	for (std::size_t i=0; i<ValueAxis.ticks.size(); ++i) {
		int y = PointY(ValueAxis.ticks[i]);
		canvas->Pen->Style = ValueAxis.ticks[i]==0? psSolid : psDot;
		canvas->Pen->Color = col_GrGrid;
		canvas->MoveTo(PlotRect.Left, y); canvas->LineTo(PlotRect.Right, y);
		GraphText(canvas, labels[i].c_str(), TRect(pad, y-line_height/2, left-pad, y+line_height/2), DT_RIGHT);
	}
	// 横軸は読み込み済みデータの行番号。先頭行が項目名なら除外する。
	int divisions = (std::min)((std::max)(1, LastRow-FirstRow),
		(std::max)(1, PlotRect.Width()/SCALED_THIS(100)));
	int previous_row = -1;
	for (int i=0; i<=divisions; ++i) {
		int row = FirstRow + static_cast<int>((static_cast<long long>(LastRow-FirstRow)*i+divisions/2)/divisions);
		if (row==previous_row) continue;
		previous_row = row;
		int x = PointX(row);
		canvas->Pen->Style = psDot;
		canvas->Pen->Color = col_GrGrid;
		canvas->MoveTo(x, PlotRect.Top); canvas->LineTo(x, PlotRect.Bottom);
		UnicodeString label = IntToStr(row+1);
		int text_width = canvas->TextWidth(label);
		int text_x = (std::max)(pad, (std::min)(width-pad-text_width, x-text_width/2));
		GraphText(canvas, label, TRect(text_x, PlotRect.Bottom+pad/2,
			text_x+text_width+1, PlotRect.Bottom+line_height));
	}
	GraphText(canvas, L"行番号（読み込み済み範囲内）",
		TRect(left, PlotRect.Bottom+line_height, PlotRect.Right, footer_y), DT_CENTER);
	canvas->Pen->Style = psSolid;
	canvas->Pen->Color = col_GrGrid;
	canvas->MoveTo(left, PlotRect.Top); canvas->LineTo(left, PlotRect.Bottom);
	canvas->LineTo(PlotRect.Right, PlotRect.Bottom);

	// 基準線は値に対応した位置に描画し、重なる線は一度だけ描く。
	int previous_y = -1;
	for (const auto &reference : references) {
		if (!std::isfinite(reference.value)) continue;
		int y = PointY(reference.value);
		if (y==previous_y) continue;
		previous_y = y;
		canvas->Pen->Color = col_GrText;
		canvas->Pen->Style = reference.style;
		canvas->MoveTo(left, y); canvas->LineTo(PlotRect.Right, y);
	}
	canvas->Pen->Style = psSolid;
	canvas->Pen->Width = SCALED_THIS(1);
	canvas->Pen->Color = col_GrLine;
	canvas->Brush->Style = bsSolid;
	canvas->Brush->Color = col_GrLine;
	const int radius = SCALED_THIS(2);
	for (std::size_t i=0; i<Values.size(); ++i) {
		int x = PointX(Values[i].row), y = PointY(Values[i].value);
		bool connected = i>0 && Values[i-1].row+1==Values[i].row;
		if (connected) {
			canvas->MoveTo(PointX(Values[i-1].row), PointY(Values[i-1].value));
			canvas->LineTo(x, y);
		}
		bool next_connected = i+1<Values.size() && Values[i].row+1==Values[i+1].row;
		if (Values.size()<=60 || (!connected && !next_connected))
			canvas->Ellipse(x-radius, y-radius, x+radius+1, y+radius+1);
	}

	int active = HoverIndex>=0? HoverIndex : SelectedIndex;
	canvas->Brush->Style = bsClear;
	if (active>=0 && active<static_cast<int>(Values.size())) {
		const auto &point = Values[active];
		int x = PointX(point.row), y = PointY(point.value);
		canvas->Pen->Style = psDot;
		canvas->Pen->Width = 1;
		canvas->Pen->Color = col_GrText;
		canvas->MoveTo(x, PlotRect.Top); canvas->LineTo(x, PlotRect.Bottom);
		canvas->Pen->Style = psSolid;
		int marker = SCALED_THIS(4);
		canvas->Ellipse(x-marker, y-marker, x+marker+1, y+marker+1);
		UnicodeString detail;
		detail.sprintf(L"行%d / 値 ", point.row+1);
		detail += GraphNumber(point.value, std::numeric_limits<long double>::digits10);
		GraphText(canvas, detail, TRect(pad, footer_y, width-pad, footer_y+line_height));
	}
	else GraphText(canvas, L"点にマウスを合わせると値を表示 / クリックで元データへ移動",
		TRect(pad, footer_y, width-pad, footer_y+line_height));
}
//---------------------------------------------------------------------------
void __fastcall TGraphForm::PaintBox1Paint(TObject *Sender)
{
	DrawGraph(PaintBox1->Canvas, PaintBox1->Width, PaintBox1->Height);
}
//---------------------------------------------------------------------------
int __fastcall TGraphForm::NearestAt(int x, int y)
{
	if (PlotRect.IsEmpty() || x<PlotRect.Left || x>PlotRect.Right || y<PlotRect.Top || y>PlotRect.Bottom) return -1;
	long double f = static_cast<long double>(x-PlotRect.Left)/PlotRect.Width();
	return CsvGraphScale::Nearest(Values, FirstRow+(LastRow-FirstRow)*f);
}
//---------------------------------------------------------------------------
void __fastcall TGraphForm::PaintBox1MouseMove(TObject *Sender, TShiftState Shift, int X, int Y)
{
	int nearest = NearestAt(X, Y);
	if (HoverIndex!=nearest) {
		HoverIndex = nearest;
		PaintBox1->Invalidate();
	}
}
//---------------------------------------------------------------------------
void __fastcall TGraphForm::PaintBox1MouseLeave(TObject *Sender)
{
	if (HoverIndex>=0) { HoverIndex = -1; PaintBox1->Invalidate(); }
}
//---------------------------------------------------------------------------
void __fastcall TGraphForm::PaintBox1MouseDown(TObject *Sender, TMouseButton Button,
	TShiftState Shift, int X, int Y)
{
	if (Button!=mbLeft) return;
	int nearest = NearestAt(X, Y);
	if (nearest<0) return;
	SelectedIndex = HoverIndex = nearest;
	PaintBox1->Invalidate();
	if (TxtViewer && DataList==TxtViewer->TxtBufList.get())
		TxtViewer->ToLine(Values[nearest].row+1, CsvCol);
}
//---------------------------------------------------------------------------
void __fastcall TGraphForm::CopyImgItemClick(TObject *Sender)
{
	auto bitmap = std::make_unique<Graphics::TBitmap>();
	bitmap->SetSize(PaintBox1->Width, PaintBox1->Height);
	DrawGraph(bitmap->Canvas, bitmap->Width, bitmap->Height);
	copy_to_Clipboard(bitmap.get());
}
//---------------------------------------------------------------------------
void __fastcall TGraphForm::ShowInfActionExecute(TObject *Sender)
{
	TAction *action = static_cast<TAction*>(Sender);
	action->Checked = !action->Checked;
	PaintBox1->Repaint();
}
