//----------------------------------------------------------------------//
// NyanFi																//
//  ドライブ使用率推移													//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "Global.h"
#include "DrvGraph.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TDriveGraph *DriveGraph =  nullptr;

//---------------------------------------------------------------------------
__fastcall TDriveGraph::TDriveGraph(TComponent* Owner)
	: TForm(Owner),
	  DlgInitialized(false),
	  DataList(std::make_unique<TStringList>()),
	  GraphTopX(0),
	  BarSize(8),
	  BarBrightness(100),
	  SttIndex(-1),
	  MinUsed(-1),
	  MaxUsed(-1)
{
}
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::FormCreate(TObject *Sender)
{
	for (int i=1; i<=16; i++) SizeComboBox->Items->Add(IntToStr(i));
	for (int brightness=20; brightness<=100; brightness+=10) {
		TMenuItem *item = new TMenuItem(BrightnessItem);
		item->Caption = IntToStr(brightness) + (brightness==100? L"%（標準）" : L"%");
		item->Tag = brightness;
		item->RadioItem = true;
		item->GroupIndex = 1;
		item->OnClick = BrightnessItemClick;
		BrightnessItem->Add(item);
	}

}
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	DlgInitialized = false;
	SttIndex = -1;

	IniFile->LoadPosInfo(this, DialogCenter);

	setup_ToolBar(OptToolBar);
	DriveComboBox->Width  = IniFile->ReadScaledIntGen(L"DrvGraphSlctrWidth", 120, this);
	OldOdrAction->Checked = IniFile->ReadBoolGen(L"DrvGraphOldOdr");
	MinMaxAction->Checked = IniFile->ReadBoolGen(L"DrvGraphMinMax");
	CursorAction->Checked = IniFile->ReadBoolGen(L"DrvGraphCursor");
	BarBrightness = std::clamp(IniFile->ReadIntGen(L"DrvGraphBrightness", 100), 20, 100);
	BarBrightness = ((BarBrightness+5)/10)*10;
	UpdateBrightnessMenu();

	AssignScaledFont(StatusBar1, SttBarFont);

	BarSize = IniFile->ReadIntGen( L"DrvGraphBarSize", 8);
	if (BarSize<1 || BarSize>16) BarSize = 8;
	SizeComboBox->ItemIndex = BarSize - 1;

	DriveName = DriveName.SubString(1, 1);
	DriveComboBox->Clear();
	int d_idx = -1;
	for (int i=0; i<DriveInfoList->Count; i++) {
		drive_info *dp = (drive_info *)DriveInfoList->Objects[i];
		if (!dp->accessible || dp->drv_type==DRIVE_CDROM) continue;
		int idx = DriveComboBox->Items->Add(
			UnicodeString().sprintf(L"%s %s", get_tkn(dp->drive_str, L'\\').c_str(), dp->label.c_str()));
		if (StartsText(DriveName, dp->drive_str)) d_idx = idx;
	}

	DataList->Clear();
	MinUsed = MaxUsed = -1;
	if (d_idx!=-1) {
		DriveComboBox->ItemIndex = d_idx;
		get_DriveLogList(DriveName, DataList.get(), MinUsed, MaxUsed);
	}
	else {
		DriveComboBox->ItemIndex = -1;
	}
	UpdateDataCache();

	Canvas->Font->Assign(Font);
	HeaderPaintBox->Height = Canvas->TextHeight(L"0") + SCALED_THIS(6);
	GraphTopX = Canvas->TextWidth(L"9999/99/99 ") + SCALED_THIS(4);

	DlgInitialized = true;

	SizeComboBoxChange(NULL);
	SetStatus(DataList->Count - 1);
}
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::FormClose(TObject *Sender, TCloseAction &Action)
{
	DlgInitialized = false;

	IniFile->SavePosInfo(this);
	IniFile->WriteScaledIntGen(L"DrvGraphSlctrWidth", DriveComboBox->Width, this);
	IniFile->WriteBoolGen(L"DrvGraphOldOdr",	OldOdrAction);
	IniFile->WriteBoolGen(L"DrvGraphMinMax",	MinMaxAction);
	IniFile->WriteBoolGen(L"DrvGraphCursor",	CursorAction);
	IniFile->WriteIntGen( L"DrvGraphBarSize",	BarSize);
	IniFile->WriteIntGen(L"DrvGraphBrightness", BarBrightness);
	DataList->Clear();
	DataCache.clear();
}
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::FormResize(TObject *Sender)
{
	HeaderPaintBox->Invalidate();
	PaintBox1->Invalidate();
}

//---------------------------------------------------------------------------
void __fastcall TDriveGraph::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}

//---------------------------------------------------------------------------
//ホイール操作
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::FormMouseWheel(TObject *Sender, TShiftState Shift, int WheelDelta,
	TPoint &MousePos, bool &Handled)
{
	//ズーム
	if (SameText(get_ShiftStr(Shift), KeyStr_Ctrl)) {
		int last_sz = BarSize;
		if (WheelDelta<0 && BarSize>1)  --BarSize;
		if (WheelDelta>0 && BarSize<16) ++BarSize;
		if (BarSize!=last_sz) {
			SizeComboBox->ItemIndex = BarSize - 1;
			SizeComboBoxChange(NULL);
		}
	}
	//スクロール
	else {
		GraphScrollBox->VertScrollBar->Position -= Sign(WheelDelta) * (std::max(BarSize*4, 8));
	}

	Handled = true;
}

//---------------------------------------------------------------------------
// スクロールしても見える使用率の目盛り
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::HeaderPaintBoxPaint(TObject *Sender)
{
	TCanvas *cv = HeaderPaintBox->Canvas;
	cv->Brush->Style = bsSolid;
	cv->Brush->Color = get_ListBgCol();
	cv->FillRect(HeaderPaintBox->ClientRect);
	cv->Font->Assign(Font);
	cv->Font->Color = get_ListFgCol();
	cv->Brush->Style = bsClear;
	int width = GraphScrollBox->ClientWidth - GraphTopX - 1;
	if (width<=0) return;
	cv->Font->Color = static_cast<TColor>(RGB(208, 112, 0));
	RECT legend = {SCALED_THIS(4), 0, GraphTopX-SCALED_THIS(4), HeaderPaintBox->Height};
	::DrawTextW(cv->Handle, L"総容量変更", -1, &legend,
		DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
	cv->Font->Color = get_ListFgCol();
	for (int percent : {0, 25, 50, 75, 100}) {
		UnicodeString text = IntToStr(percent) + L"%";
		int x = GraphTopX + width * percent / 100;
		int text_width = cv->TextWidth(text);
		if (percent==100) x -= text_width;
		else if (percent!=0) x -= text_width/2;
		cv->TextOut(x, SCALED_THIS(2), text);
	}
}
//---------------------------------------------------------------------------
//描画
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::PaintBox1Paint(TObject *Sender)
{
	CapacityLabels.clear();
	TCanvas *cv = PaintBox1->Canvas;

	cv->Brush->Color = get_ListBgCol();
	cv->FillRect(PaintBox1->ClientRect);

	if (DataList->Count>0) {
		int xw	= GraphScrollBox->ClientWidth - GraphTopX - 1;
		if (xw<=0) return;

		int x25 = GraphTopX + xw * 0.25;
		int x50 = GraphTopX + xw * 0.50;
		int x75 = GraphTopX + xw * 0.75;
		int x_min = GraphTopX + xw * MinUsed;
		int x_max = GraphTopX + xw * MaxUsed;
		int x_cur = -1;
		if (SttIndex>=0 && SttIndex<DataList->Count) {
			const DriveLogData &data = DataCache[SttIndex];
			if (data.UsedRatio>=0.0) x_cur = GraphTopX + xw * data.UsedRatio;
		}

		TColor col_grid = AdjustColor(col_bgPrgBar, 32);
		cv->Pen->Width	= SCALED_THIS(1);
		cv->Font->Assign(Font);

		int yt	= 0;
		int ym	= cv->TextHeight(L"9") * 1.5;	//***
		int idx = OldOdrAction->Checked? 0 : DataList->Count - 1;
		for (int i=0,yp=0; i<DataList->Count; i++,yp+=BarSize) {
			const DriveLogData &data = DataCache[idx];
			//日付
			if (yp>=yt) {
				cv->Font->Color = get_ListFgCol();
				cv->TextOut(SCALED_THIS(4), yp, data.CapacityChanged? L"*" + data.Date : data.Date);
				yt = yp + ym;
			}
			//グラフ
			if (data.UsedRatio>=0.0)
				DrawBar(cv, Rect(GraphTopX, yp, GraphTopX + xw, yp + BarSize), data.UsedRatio);
			//グリッド
			cv->Pen->Color = col_grid;
			cv->MoveTo(x25, yp);  cv->LineTo(x25, yp + BarSize);
			cv->MoveTo(x50, yp);  cv->LineTo(x50, yp + BarSize);
			cv->MoveTo(x75, yp);  cv->LineTo(x75, yp + BarSize);
			//Min/Max ライン
			if (MinMaxAction->Checked) {
				cv->Pen->Color = clBlue;
				cv->MoveTo(x_min, yp);  cv->LineTo(x_min, yp + BarSize);
				cv->Pen->Color = clRed;
				cv->MoveTo(x_max, yp);  cv->LineTo(x_max, yp + BarSize);
			}
			//Cur ライン
			if (CursorAction->Checked && x_cur!=-1) {
				cv->Pen->Color = col_Cursor;
				cv->MoveTo(x_cur, yp);  cv->LineTo(x_cur, yp + BarSize);
			}

			// 総容量が変わった二つの記録の間を示す。
			if (data.CapacityChanged) {
				int y = OldOdrAction->Checked? yp : yp + BarSize;
				cv->Pen->Color = static_cast<TColor>(RGB(208, 112, 0));
				cv->Pen->Width = SCALED_THIS(2);
				cv->Pen->Style = psSolid;
				cv->MoveTo(0, y); cv->LineTo(GraphScrollBox->ClientWidth, y);
				cv->Pen->Width = SCALED_THIS(1);
			}

			//ラインカーソル
			if (idx==SttIndex) {
				alpha_blend_Rect(cv, Rect(0, yp, GraphScrollBox->ClientWidth, yp + BarSize), col_Cursor, 64);
			}

			idx += OldOdrAction->Checked? 1 : -1;
		}

		// 棒の上書きが終わってから変更ラベルを描く。密集時もラベルを重ねない。
		TRect clip = cv->ClipRect;
		int padding = SCALED_THIS(4);
		int label_height = cv->TextHeight(L"総容量変更") + padding*2;
		int next_label_y = clip.Top;
		idx = OldOdrAction->Checked? 0 : DataList->Count - 1;
		for (int i=0; i<DataList->Count; ++i, idx+=OldOdrAction->Checked? 1 : -1) {
			if (!DataCache[idx].CapacityChanged || idx==0) continue;
			int boundary = i*BarSize + (OldOdrAction->Checked? 0 : BarSize);
			if (boundary<clip.Top || boundary>=clip.Bottom || clip.Height()<label_height) continue;
			int top = std::max(static_cast<int>(clip.Top),
				std::min(static_cast<int>(clip.Bottom)-label_height, boundary-label_height/2));
			if (top<next_label_y) continue;
			const auto &current = DataCache[idx];
			const auto &previous = DataCache[idx-1];
			UnicodeString label = UnicodeString().sprintf(L"総容量変更 %s → %s",
				get_size_str_T(previous.UsedSize+previous.FreeSize, 1).c_str(),
				get_size_str_T(current.UsedSize+current.FreeSize, 1).c_str());
			if (cv->TextWidth(label)+padding*4>xw) label = L"総容量変更";
			int label_width = cv->TextWidth(label)+padding*2;
			if (label_width+padding*2>xw) continue;
			int right = GraphScrollBox->ClientWidth-padding;
			cv->Brush->Style = bsSolid;
			cv->Brush->Color = get_ListBgCol();
			cv->Pen->Color = static_cast<TColor>(RGB(208, 112, 0));
			cv->Pen->Style = psSolid;
			cv->Pen->Width = SCALED_THIS(1);
			CapacityLabels.emplace_back(TRect(right-label_width, top, right, top+label_height), idx);
			cv->Rectangle(right-label_width, top, right, top+label_height);
			cv->Font->Color = get_ListFgCol();
			cv->Brush->Style = bsClear;
			cv->TextOut(right-label_width+padding, top+padding, label);
			next_label_y = top+label_height+padding;
		}
	}
}

//---------------------------------------------------------------------------
void __fastcall TDriveGraph::PaintBox1MouseDown(TObject *Sender, TMouseButton Button,
	TShiftState Shift, int X, int Y)
{
	if (Button==mbLeft && DataList->Count>0 && BarSize>0 && X>=0 && X<GraphScrollBox->ClientWidth && Y>=0) {
		int index = -1;
		for (const auto &label : CapacityLabels) {
			if (label.first.Contains(TPoint(X, Y))) { index = label.second; break; }
		}
		if (index<0) {
			int p = Y/BarSize;
			if (p>=DataList->Count) return;
			index = OldOdrAction->Checked? p : DataList->Count - 1 - p;
		}
		SetStatus(index);
		PaintBox1->Invalidate();
		HiddenEdit->SetFocus();
	}
}

//---------------------------------------------------------------------------
// ログを描画用に解析
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::UpdateDataCache()
{
	DataCache.clear();
	DataCache.reserve(DataList->Count);
	for (int i=0; i<DataList->Count; i++) {
		UnicodeString lbuf = DataList->Strings[i];
		DriveLogData data;
		data.Date = get_csv_item(lbuf, 0);
		data.UsedSize = StrToInt64Def(get_csv_item(lbuf, 2), -1);
		data.FreeSize = StrToInt64Def(get_csv_item(lbuf, 3), -1);
		data.UsedRatio = -1.0;
		double total_size = static_cast<double>(data.UsedSize) + static_cast<double>(data.FreeSize);
		if (data.UsedSize>=0 && data.FreeSize>=0 && total_size>0)
			data.UsedRatio = data.UsedSize / total_size;
		data.CapacityChanged = false;
		if (!DataCache.empty() && data.UsedRatio>=0.0 && DataCache.back().UsedRatio>=0.0) {
			const auto &previous = DataCache.back();
			unsigned __int64 current_total = static_cast<unsigned __int64>(data.UsedSize) + data.FreeSize;
			unsigned __int64 previous_total = static_cast<unsigned __int64>(previous.UsedSize) + previous.FreeSize;
			data.CapacityChanged = current_total!=previous_total;
		}
		DataCache.push_back(data);
	}
}

//---------------------------------------------------------------------------
//ステータスバー情報の設定
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::SetStatus(int idx)
{
	UnicodeString msg;
	SttIndex = -1;
	if (idx>=0 && idx<DataList->Count) {
		SttIndex = idx;
		const DriveLogData &data = DataCache[idx];
		msg = data.Date;

		if (data.UsedRatio>=0.0) {
			//使用
			msg.cat_sprintf(L"  %4.1f%% %s Used",
					100.0 * data.UsedRatio, get_size_str_T(data.UsedSize, 1).c_str());
			//差分
			if (idx>0) {
				__int64 used_yd = DataCache[idx - 1].UsedSize;
				if (used_yd>=0) {
					if (data.UsedSize>=used_yd)
						msg.cat_sprintf(L"(+%s)", get_size_str_T(data.UsedSize - used_yd, 1).c_str());
					else
						msg.cat_sprintf(L"(-%s)", get_size_str_T(used_yd - data.UsedSize, 1).c_str());
				}
			}
			//空き
			msg.cat_sprintf(L"/ %s Free", get_size_str_T(data.FreeSize, 1).c_str());
		}

		if (data.CapacityChanged && idx>0) {
			const auto &previous = DataCache[idx - 1];
			UnicodeString change = UnicodeString().sprintf(L"【総容量変更: %s → %s】 ",
				get_size_str_T(previous.UsedSize + previous.FreeSize, 1).c_str(),
				get_size_str_T(data.UsedSize + data.FreeSize, 1).c_str());
			msg = change + msg;
		}

		//スクロール位置の調整
		int yp = BarSize * (OldOdrAction->Checked? idx : DataList->Count - 1 - idx);
		if (yp < GraphScrollBox->VertScrollBar->Position)
			GraphScrollBox->VertScrollBar->Position = std::max(yp - BarSize, 0);
		else if (yp > (GraphScrollBox->VertScrollBar->Position + GraphScrollBox->ClientHeight - BarSize))
			GraphScrollBox->VertScrollBar->Position = (yp + BarSize - GraphScrollBox->ClientHeight);
	}

	StatusBar1->Panels->Items[0]->Text = msg;
	StatusBar1->Hint = msg;
}
//---------------------------------------------------------------------------
//ドライブの変更
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::DriveComboBoxChange(TObject *Sender)
{
	if (!DlgInitialized) return;

	DataList->Clear();
	MinUsed = MaxUsed = -1;
	int idx = DriveComboBox->ItemIndex;
	if (idx>=0 && idx<DriveComboBox->Items->Count) {
		DriveName = get_tkn(DriveComboBox->Text, L':');
		get_DriveLogList(DriveName, DataList.get(), MinUsed, MaxUsed);
	}
	UpdateDataCache();

	GraphScrollBox->VertScrollBar->Range = DataList->Count * BarSize + 20;
	SetStatus(DataList->Count - 1);
	PaintBox1->Invalidate();
}
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::OptComboBoxKeyDown(TObject *Sender, WORD &Key,
	TShiftState Shift)
{
	if (contained_wd_i(KeysStr_ToList, get_KeyStr(Key, Shift))) HiddenEdit->SetFocus();
}

//---------------------------------------------------------------------------
//棒幅
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::SizeComboBoxChange(TObject *Sender)
{
	if (!DlgInitialized) return;

	int idx = SizeComboBox->ItemIndex;
	if (idx<0 || idx>=SizeComboBox->Items->Count) return;

	BarSize = idx + 1;
	GraphScrollBox->VertScrollBar->Range = DataList->Count * BarSize + 20;
	SetStatus(SttIndex);
	PaintBox1->Invalidate();
}
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::SizeBtnClick(TObject *Sender)
{
	SizeComboBox->SetFocus();
}

//---------------------------------------------------------------------------
void __fastcall TDriveGraph::ToggleActionExecute(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = !ap->Checked;

	if (DlgInitialized) {
		if (ap==OldOdrAction) SetStatus(SttIndex);
		PaintBox1->Invalidate();
	}
}

//---------------------------------------------------------------------------
//キー操作
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::HiddenEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	HiddenEdit->Text = EmptyStr;

	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);

	if (contained_wd_i(L"NextDrive|PrevDrive", cmd_F) && DriveComboBox->Items->Count>1) {
		int idx = DriveComboBox->ItemIndex;
		if (SameText(cmd_F, L"NextDrive"))
			idx = (idx<DriveComboBox->Items->Count-1)? idx + 1 : 0;
		else
			idx = (idx>0)? idx - 1 : DriveComboBox->Items->Count-1;
		DriveComboBox->ItemIndex = idx;
		DriveComboBoxChange(NULL);
		Key = 0;
		return;
	}

	bool is_old  = OldOdrAction->Checked;
	bool is_down = SameText(cmd_F, L"CursorDown") || contained_wd_i(KeysStr_CsrDown, KeyStr);
	bool is_up	 = SameText(cmd_F, L"CursorUp")   || contained_wd_i(KeysStr_CsrUp,   KeyStr);
	bool is_inc  =  is_old? is_down : is_up;
	bool is_dec  = !is_old? is_down : is_up;
	int  max_idx = DataList->Count - 1;

	int idx = (is_dec && SttIndex>0)? SttIndex - 1 :
		(is_inc && SttIndex<max_idx)? SttIndex + 1 :
		(SameText(cmd_F, L"CursorTop") || equal_HOME(KeyStr))? ( is_old? 0 : max_idx) :
		(SameText(cmd_F, L"CursorEnd") ||  equal_END(KeyStr))? (!is_old? 0 : max_idx) : -1;

	if (idx!=-1) {
		SetStatus(idx);
		PaintBox1->Invalidate();
		Key = 0;
	}
}
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::HiddenEditEnterExit(TObject *Sender)
{
	HiddenEdit->Text = EmptyStr;
	PaintBox1->Invalidate();
}
//---------------------------------------------------------------------------

//---------------------------------------------------------------------------
// この画面の棒だけに明るさを適用する。使用率による配色は共通処理と同じ。
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::DrawBar(TCanvas *canvas, TRect rect, double ratio)
{
	TColor original_color = canvas->Brush->Color;
	TBrushStyle original_style = canvas->Brush->Style;
	canvas->Brush->Style = bsSolid;
	canvas->Brush->Color = col_bgPrgBar;
	canvas->FillRect(rect);
	rect.Right = rect.Left + rect.Width()*ratio;
	TColor color = ratio<=0.5? clLime : static_cast<TColor>(RGB(
		std::min(static_cast<int>((ratio-0.5)*1020), 255),
		std::min(static_cast<int>((1.0-ratio)*1020), 255), 0));
	canvas->Brush->Color = RatioCol(color, BarBrightness/100.0f);
	canvas->FillRect(rect);
	canvas->Brush->Color = original_color;
	canvas->Brush->Style = original_style;
}
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::UpdateBrightnessMenu()
{
	for (int i=0; i<BrightnessItem->Count; ++i)
		BrightnessItem->Items[i]->Checked = (BrightnessItem->Items[i]->Tag==BarBrightness);
}
//---------------------------------------------------------------------------
void __fastcall TDriveGraph::BrightnessItemClick(TObject *Sender)
{
	TMenuItem *item = static_cast<TMenuItem*>(Sender);
	BarBrightness = std::clamp(static_cast<int>(item->Tag), 20, 100);
	UpdateBrightnessMenu();
	PaintBox1->Invalidate();
}
