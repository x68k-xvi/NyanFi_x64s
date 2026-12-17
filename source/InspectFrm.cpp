//----------------------------------------------------------------------//
// NyanFi																//
//  インスペクタ														//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "Global.h"
#include "InspectFrm.h"
#include "inspector_values.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TInspectForm *InspectForm;

//---------------------------------------------------------------------------
__fastcall TInspectForm::TInspectForm(TComponent* Owner)
	: TForm(Owner),
	  ColorRef(clBlack),
	  DisplayAddress(-1),
	  HasSnapshot(false),
	  CopySource(nullptr),
	  Address(-1)
{
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::FormCreate(TObject *Sender)
{
	CopySource = InspectGrid;
	InspectScrPanel = std::make_unique<UsrScrollPanel>(
		InspectPanel, InspectGrid, USCRPNL_FLAG_P_WP | USCRPNL_FLAG_G_WP | USCRPNL_FLAG_HS);
	CodeScrPanel = std::make_unique<UsrScrollPanel>(
		CodePanel, CodePageGrid, USCRPNL_FLAG_P_WP | USCRPNL_FLAG_G_WP | USCRPNL_FLAG_HS);
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::FormShow(TObject *Sender)
{
	IniFile->LoadPosInfo(this);

	SetToolWinBorder(this);
	setup_ToolBar(OptToolBar);

	GridPanel->Height		 = IniFile->ReadScaledIntGen(L"InspectGridHeight", 200, this);
	UnsignedAction->Checked  = IniFile->ReadBoolGen(L"InspectUnsigned");
	BigEndianAction->Checked = IniFile->ReadBoolGen(L"InspectBigEndian");
	ShowHexAction->Checked = IniFile->ReadBoolGen(L"InspectShowHex");
	ControlsAction->Checked = IniFile->ReadBoolGen(L"InspectControls");
	FreezeAction->Checked = false;
	HasSnapshot = false;

	AssignScaledFont(InsStatusBar, ViewerFont);

	TStringGrid *gp = InspectGrid;
	InitializeListGrid(gp, ViewerFont);
	InitializeListHeader(InspectHeader, L"型|値");
	IniFile->LoadGridColWidth(gp, 2, 180,200);
	set_HeaderFromGrid(gp, InspectHeader);
	set_UsrScrPanel(InspectScrPanel.get());
	gp->RowCount = 8;
	InspectScrPanel->UpdateKnob();

	gp = CodePageGrid;
	InitializeListGrid(gp, ViewerFont);
	InitializeListHeader(CodePageHeader, L"文字コード|文字列");
	IniFile->LoadGridColWidth(gp, 2, 120,280);
	set_HeaderFromGrid(gp, CodePageHeader);
	set_UsrScrPanel(CodeScrPanel.get());
	gp->RowCount = get_line_count(CodePageList);
	CodeScrPanel->UpdateKnob();

	GridSplitter->Color = get_SplitterCol();

	OptCheckBoxClick(nullptr);
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::FormHide(TObject *Sender)
{
	IniFile->SavePosInfo(this);
	IniFile->SaveGridColWidth(InspectGrid);
	IniFile->SaveGridColWidth(CodePageGrid);

	IniFile->WriteScaledIntGen(L"InspectGridHeight", GridPanel->Height, this);
	IniFile->WriteBoolGen(L"InspectUnsigned",	UnsignedAction);
	IniFile->WriteBoolGen(L"InspectBigEndian",	BigEndianAction);
	IniFile->WriteBoolGen(L"InspectShowHex", ShowHexAction);
	IniFile->WriteBoolGen(L"InspectControls", ControlsAction);
	FreezeAction->Checked = false;
	HasSnapshot = false;
	DisplayBytes.Length = 0;
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (Key==VK_ESCAPE) { Close(); Key = 0; }
	else if (Key==VK_F6) { Application->MainForm->SetFocus(); Key = 0; }
	else if (Key=='C' && Shift.Contains(ssCtrl) && !Shift.Contains(ssAlt)) {
		CopyItemClick(Shift.Contains(ssShift)? CopyRowItem : CopyItem);
		Key = 0;
	}
}

//---------------------------------------------------------------------------
//ヘッダの描画
//---------------------------------------------------------------------------
void __fastcall TInspectForm::InsStatusBarDrawPanel(TStatusBar *StatusBar, TStatusPanel *Panel,
	const TRect &Rect)
{
	TCanvas *cv = StatusBar->Canvas;
	cv->Brush->Color = get_InfHdrBgCol();
	cv->FillRect(Rect);
	cv->Font->Color  = get_InfHdrFgCol();
	cv->TextRect(Rect, Rect.Left + SCALED_THIS(2), Rect.Top, Panel->Text);
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::InspectHeaderDrawSection(THeaderControl *HeaderControl,
	THeaderSection *Section, const TRect &Rect, bool Pressed)
{
	draw_SortHeader(HeaderControl, Section, Rect);
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::InspectHeaderResize(TObject *Sender)
{
	set_HeaderFromGrid(InspectGrid, InspectHeader);
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::InspectHeaderSectionResize(THeaderControl *HeaderControl,
	THeaderSection *Section)
{
	set_GridFromHeader(InspectHeader, InspectGrid);
	InspectScrPanel->UpdateKnob();
}

//---------------------------------------------------------------------------
//コードページ・ヘッダの描画
//---------------------------------------------------------------------------
void __fastcall TInspectForm::CodePageHeaderDrawSection(THeaderControl *HeaderControl,
	THeaderSection *Section, const TRect &Rect, bool Pressed)
{
	draw_SortHeader(HeaderControl, Section, Rect);
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::CodePageHeaderResize(TObject *Sender)
{
	set_HeaderFromGrid(CodePageGrid, CodePageHeader);
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::CodePageHeaderSectionResize(THeaderControl *HeaderControl,
		THeaderSection *Section)
{
	set_GridFromHeader(CodePageHeader, CodePageGrid);
	CodeScrPanel->UpdateKnob();
}

//---------------------------------------------------------------------------
void __fastcall TInspectForm::OptCheckBoxClick(TObject *Sender)
{
	const wchar_t * const names[] = {
		UnsignedAction->Checked? L"uint8 (8-bit)" : L"int8 (8-bit)",
		UnsignedAction->Checked? L"uint16 (16-bit)" : L"int16 (16-bit)",
		UnsignedAction->Checked? L"uint32 (32-bit)" : L"int32 (32-bit)",
		UnsignedAction->Checked? L"uint64 (64-bit)" : L"int64 (64-bit)",
		L"float (32-bit)", L"double (64-bit)",
		L"synchsafe (28-bit, BE固定)", L"COLORREF (0x00BBGGRR)"
	};
	for (int i=0; i<8; ++i) InspectGrid->Cells[0][i] = names[i];
	UpdateValue();
}

//---------------------------------------------------------------------------
// 表示の固定中も Address/Bytes は呼び出し側から更新されるため、表示用に分離する。
//---------------------------------------------------------------------------
void __fastcall TInspectForm::UpdateValue()
{
	if (UnInitializing) return;
	if (!FreezeAction->Checked || !HasSnapshot) {
		DisplayAddress = Bytes.Length>0? Address : -1;
		DisplayBytes.Length = std::min<__int64>(Bytes.Length, 128);
		for (int i=0; i<DisplayBytes.Length; ++i) DisplayBytes[i] = Bytes[i];
		HasSnapshot = true;
	}
	const bool big = BigEndianAction->Checked;
	const int available = DisplayBytes.Length;
	Caption = FreezeAction->Checked? L"インスペクタ [表示固定]" : L"インスペクタ";
	UnicodeString header = L"データなし";
	if (DisplayAddress>=0 && available>0) {
		header = get_AddrStr(DisplayAddress) + L"  ";
		header += InspectorValues::ByteList(&DisplayBytes[0], std::min(available, 8)).c_str();
		header += L"  ";
		for (int i=0; i<std::min(available, 8); ++i)
			header += DisplayBytes[i]>=0x20 && DisplayBytes[i]<=0x7e? WideChar(DisplayBytes[i]) : L'.';
	}
	UnicodeString mode = UnicodeString(big? L"BE" : L"LE") +
		(UnsignedAction->Checked? L" / 符号なし" : L" / 符号あり");
	InsStatusBar->Panels->Items[0]->Text = header;
	InsStatusBar->Hint = header + UnicodeString().sprintf(L"\r\n解析対象 %d バイト / ", available) + mode +
		L"\r\n文字コードの一覧はコードページごとに解釈します。F6：バイナリ画面に戻る";

	TStringGrid *grid = InspectGrid;
	const int required[] = {1, 2, 4, 8, 4, 8, 4, 4};
	for (int row=0; row<8; ++row)
		grid->Cells[1][row] = available<required[row]?
			UnicodeString().sprintf(L"不足：残り%d / 必要%dバイト", available, required[row]) : EmptyStr;
	ColorRef = clBlack;
	const unsigned counts[] = {1, 2, 4, 8};
	for (int row=0; row<4; ++row) {
		unsigned count = counts[row];
		if (available<static_cast<int>(count)) continue;
		auto value = InspectorValues::ReadUnsigned(&DisplayBytes[0], count, big);
		UnicodeString text = InspectorValues::Integer(value, count*8, UnsignedAction->Checked).c_str();
		if (ShowHexAction->Checked) text += L" (" + UnicodeString(InspectorValues::Hex(value, count).c_str()) + L")";
		if (row==0) {
			text += L" / ";
			for (int bit=7; bit>=0; --bit) text += (value & (1U<<bit))? L'1' : L'0';
			if (value>=0x20 && value<=0x7e) text.cat_sprintf(L" '%c'", static_cast<int>(value));
		}
		grid->Cells[1][row] = text;
	}
	if (available>=4) {
		grid->Cells[1][4] = InspectorValues::Float(InspectorValues::ReadFloat<float>(&DisplayBytes[0], big)).c_str();
		auto color = static_cast<std::uint32_t>(InspectorValues::ReadUnsigned(&DisplayBytes[0], 4, big));
		ColorRef = static_cast<TColor>(RGB(color&255, (color>>8)&255, (color>>16)&255));
		UnicodeString text = UnicodeString().sprintf(L"R:%u, G:%u, B:%u", color&255, (color>>8)&255, (color>>16)&255);
		if (ShowHexAction->Checked) text += L" ("+UnicodeString(InspectorValues::Hex(color, 4).c_str())+L")";
		grid->Cells[1][7] = text;
		std::uint32_t synchsafe = 0;
		if (InspectorValues::Synchsafe(&DisplayBytes[0], synchsafe)) {
			text = InspectorValues::Integer(synchsafe, 28, true).c_str();
			if (ShowHexAction->Checked) text += L" ("+UnicodeString(InspectorValues::Hex(synchsafe, 4).c_str())+L")";
			grid->Cells[1][6] = text;
		}
		else grid->Cells[1][6] = L"形式不正：各バイトの最上位ビットは0である必要があります";
	}
	if (available>=8)
		grid->Cells[1][5] = InspectorValues::Float(InspectorValues::ReadFloat<double>(&DisplayBytes[0], big)).c_str();

	// 文字解析は数値に必要な4バイトという制約を設けない。
	auto pages = std::make_unique<TStringList>();
	pages->Text = CodePageList;
	grid = CodePageGrid;
	if (grid->RowCount!=pages->Count) grid->RowCount = std::max(pages->Count, 1);
	for (int row=0; row<pages->Count; ++row) {
		int code_page = pages->ValueFromIndex[row].ToIntDef(0);
		grid->Cells[0][row] = code_page==1252? L"Windows-1252" :
			(code_page==1200? L"UTF-16 (LE)" : pages->Names[row]);
		grid->Cells[1][row] = available>0? EmptyStr : L"データなし";
		if (available==0) continue;
		try {
			int count = available;
			bool partial = (code_page==1200 || code_page==1201) && count%2!=0;
			if (partial) --count;
			if (count==0) {
				grid->Cells[1][row] = L"不足：UTF-16には2バイト必要です";
				continue;
			}
			std::unique_ptr<TEncoding> encoding(TEncoding::GetEncoding(code_page));
			UnicodeString decoded = encoding->GetString(DisplayBytes, 0, count);
			UnicodeString text = InspectorValues::Text(std::wstring(decoded.c_str(), decoded.Length()), ControlsAction->Checked).c_str();
			if (partial) text += L" [末尾1バイト未完]";
			grid->Cells[1][row] = text;
		}
		catch (...) { grid->Cells[1][row] = L"デコード不可（不正なデータ・未対応コードページ等）"; }
	}
}

//---------------------------------------------------------------------------
//セルの描画
//---------------------------------------------------------------------------
void __fastcall TInspectForm::InspectGridDrawCell(TObject *Sender, System::LongInt ACol, System::LongInt ARow,
		TRect &Rect, TGridDrawState State)
{
	TStringGrid *grid = static_cast<TStringGrid*>(Sender);
	TCanvas *canvas = grid->Canvas;
	canvas->Font->Assign(grid->Font);
	bool selected = State.Contains(gdSelected);
	canvas->Brush->Color = selected? col_selItem : get_ListBgCol();
	canvas->FillRect(Rect);
	canvas->Font->Color = selected && is_SelFgCol(State)? col_fgSelItem : get_ListFgCol();
	int x = Rect.Left + SCALED_THIS(4), y = Rect.Top + get_TopMargin2(canvas);
	UnicodeString text = grid->Cells[ACol][ARow];
	// 部分的な TextOut が隣のセルへはみ出すことを防ぐ。
	int saved = ::SaveDC(canvas->Handle);
	::IntersectClipRect(canvas->Handle, Rect.Left, Rect.Top, Rect.Right, Rect.Bottom);
	if (grid==InspectGrid && ACol==1 && ARow==7 && DisplayBytes.Length>=4) {
		TRect swatch = Rect;
		swatch.Right = std::min(static_cast<int>(Rect.Right), static_cast<int>(Rect.Left)+SCALED_THIS(36));
		InflateRect(swatch, SCALED_THIS(-2), SCALED_THIS(-4));
		TColor background = canvas->Brush->Color;
		canvas->Brush->Color = ColorRef; canvas->FillRect(swatch);
		canvas->Brush->Color = clLtGray; canvas->FrameRect(swatch);
		canvas->Brush->Color = background;
		x += SCALED_THIS(36);
	}
	if (grid==CodePageGrid) TabCrTextOut(text, canvas, x, y, canvas->Font->Color, Rect.Right);
	else canvas->TextRect(Rect, x, y, text);
	::RestoreDC(canvas->Handle, saved);
	canvas->Pen->Width = SCALED_THIS(1);
	canvas->Pen->Color = SelectWorB(canvas->Brush->Color, 0.3);
	canvas->MoveTo(Rect.Right, Rect.Top); canvas->LineTo(Rect.Right, Rect.Bottom);
}
//---------------------------------------------------------------------------
// コピーの範囲はメニューに明記し、右クリックした一覧を優先する。
//---------------------------------------------------------------------------
void __fastcall TInspectForm::CopyItemClick(TObject *Sender)
{
	TMenuItem *item = static_cast<TMenuItem*>(Sender);
	TStringGrid *grid = CopySource? CopySource : InspectGrid;
	UnicodeString text;
	if (item->Tag==3) {
		if (DisplayBytes.Length>0)
			text = InspectorValues::ByteList(&DisplayBytes[0], std::min<__int64>(DisplayBytes.Length, 8)).c_str();
	}
	else if (item->Tag==2) {
		text = InsStatusBar->Panels->Items[0]->Text + L"\r\n";
		text += UnicodeString(BigEndianAction->Checked? L"BE" : L"LE") +
			(UnsignedAction->Checked? L" / 符号なし\r\n" : L" / 符号あり\r\n");
		for (int row=0; row<InspectGrid->RowCount; ++row)
			text += InspectGrid->Cells[0][row] + L"\t" + InspectGrid->Cells[1][row] + L"\r\n";
	}
	else if (grid->Row>=0 && grid->Row<grid->RowCount) {
		if (item->Tag==1) text = grid->Cells[0][grid->Row] + L"\t";
		text += grid->Cells[1][grid->Row];
	}
	copy_to_Clipboard(text);
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::PopupMenu1Popup(TObject *Sender)
{
	if (PopupMenu1->PopupComponent==CodePageGrid) CopySource = CodePageGrid;
	else if (PopupMenu1->PopupComponent==InspectGrid) CopySource = InspectGrid;
	CopyBytesItem->Enabled = DisplayBytes.Length>0;
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::GridEnter(TObject *Sender)
{
	CopySource = static_cast<TStringGrid*>(Sender);
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::GridMouseDown(TObject *Sender, TMouseButton Button, TShiftState Shift, int X, int Y)
{
	TStringGrid *grid = static_cast<TStringGrid*>(Sender);
	CopySource = grid;
	if (Button==mbRight) {
		int column, row;
		grid->MouseToCell(X, Y, column, row);
		if (row>=0 && row<grid->RowCount) grid->Row = row;
	}
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::GridMouseMove(TObject *Sender, TShiftState Shift, int X, int Y)
{
	TStringGrid *grid = static_cast<TStringGrid*>(Sender);
	int column, row;
	grid->MouseToCell(X, Y, column, row);
	if (row>=0 && row<grid->RowCount && column>=0 && column<grid->ColCount)
		grid->Hint = grid->Cells[0][row] + L"\r\n" + grid->Cells[1][row];
	else grid->Hint = EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::DisplayOptionExecute(TObject *Sender)
{
	TAction *action = static_cast<TAction*>(Sender);
	action->Checked = !action->Checked;
	OptCheckBoxClick(nullptr);
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::FreezeActionExecute(TObject *Sender)
{
	FreezeAction->Checked = !FreezeAction->Checked;
	UpdateValue();
}

//---------------------------------------------------------------------------
void __fastcall TInspectForm::UnsignedActionExecute(TObject *Sender)
{
	UnsignedAction->Checked = !UnsignedAction->Checked;
	OptCheckBoxClick(nullptr);
}
//---------------------------------------------------------------------------
void __fastcall TInspectForm::BigEndianActionExecute(TObject *Sender)
{
	BigEndianAction->Checked = !BigEndianAction->Checked;
	OptCheckBoxClick(nullptr);
}
//---------------------------------------------------------------------------

