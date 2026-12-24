//----------------------------------------------------------------------//
// NyanFi																//
//  JSONビューア														//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "JsonView.h"
#include <memory>

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TJsonViewer *JsonViewer = nullptr;

//---------------------------------------------------------------------------
__fastcall TJsonViewer::TJsonViewer(TComponent* Owner)
	: TForm(Owner),
	  FViewBusy(false),
	  isJsonErr(false),
	  ErrLine(0),
	  KeyHandled(false),
	  isClip(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::FormCreate(TObject *Sender)
{
	isClip     = false;
	isJsonErr  = false;
	KeyHandled = false;
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	AutoCheckBox->Checked = IniFile->ReadBoolGen(L"JsonViewAutoExp");
	NamCheckBox->Checked  = IniFile->ReadBoolGen(L"JsonViewFindName",	true);
	ValCheckBox->Checked  = IniFile->ReadBoolGen(L"JsonViewFindVal",	true);

	JsonTreeView->Items->Clear();
	JsonTreeView->Color = get_ListBgCol();

	AssignScaledFont(JsonTreeView, ListFont);
	AssignScaledFont(StatusBar1, SttBarFont);

	Caption = (isClip? UnicodeString(L"クリップボード") : yen_to_delimiter(FileName)) + L" - JSONビューア";

	::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::WmFormShowed(TMessage &msg)
{
	Repaint();

	ErrMsg	  = EmptyStr;
	isJsonErr = false;
	ErrLine	  = 0;

	ViewBusy  = true;
	JsonTreeView->SetFocus();
	JsonTreeView->LockDrawing();
	{
		struct TJsonViewCleanup {
			TJsonViewer *Viewer;
			~TJsonViewCleanup() {
				Viewer->JsonTreeView->UnlockDrawing();
				Viewer->ViewBusy = false;
			}
		} jsonViewCleanup = { this };
		try {
			auto fbuf = std::make_unique<TStringList>();
			if (isClip) {
				fbuf->Text = GetClipboardText();
			}
			else {
				if (load_text_ex(FileName, fbuf.get())==0) UserAbort(USTR_FileNotOpen);
			}
			if (Trim(fbuf->Text).IsEmpty()) UserAbort(USTR_NoObject);
			OrgText = fbuf->Text;
			JsonDocument.reset(TJSONObject::ParseJSONValue(OrgText, false, true));	//RaiseExc = true
			AssignJsonView(JsonDocument.get(), nullptr);

			TTreeNode *top_node = JsonTreeView->Items->GetFirstNode();
			if (top_node) {
				top_node->Selected = true;
				top_node->Expanded = true;
			}
		}
		catch (EJSONParseException &e) {
			ErrMsg	= e.Message;
			ErrLine = e.Line;
		}
		catch (Exception &e) {
			ErrMsg = e.Message;
		}
	}

	if (!ErrMsg.IsEmpty()) {
		isJsonErr = true;
		JsonTreeView->Items->Clear();
		AddJsonNode(nullptr, L"ERROR: " + ErrMsg);
		StatusBar1->Panels->Items[0]->Text = LoadUsrMsg(USTR_FaildLoad);
	}
}

//---------------------------------------------------------------------------
void __fastcall TJsonViewer::FormClose(TObject *Sender, TCloseAction &Action)
{
	JsonTreeView->Items->Clear();
	JsonDocument.reset();
	FileName  = EmptyStr;
	OrgText   = EmptyStr;
	isClip	  = false;

	IniFile->SavePosInfo(this);
	IniFile->WriteBoolGen(L"JsonViewAutoExp",	AutoCheckBox);
	IniFile->WriteBoolGen(L"JsonViewFindName",	NamCheckBox);
	IniFile->WriteBoolGen(L"JsonViewFindVal",	ValCheckBox);
}

//---------------------------------------------------------------------------
void __fastcall TJsonViewer::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
//ツリービューに割り当て
//	Data に解析済み JSON ノードへの参照を設定
//---------------------------------------------------------------------------
TTreeNode* __fastcall TJsonViewer::AddJsonNode(TTreeNode *Parent, const UnicodeString &Text,
	TJSONValue *Value, TJSONPair *Pair, const UnicodeString &LiteralJson)
{
	std::unique_ptr<JsonNodeData> data;
	if (Value || Pair || !LiteralJson.IsEmpty()) {
		data = std::make_unique<JsonNodeData>();
		data->Value = Value;
		data->Pair = Pair;
		data->LiteralJson = LiteralJson;
	}
	TTreeNode *node = JsonTreeView->Items->AddChildObject(
		Parent, Text, static_cast<void*>(data.get()));
	if (data) data.release();
	return node;
}

//---------------------------------------------------------------------------
void __fastcall TJsonViewer::AssignJsonView(TJSONValue *val, TTreeNode *np)
{
	if (!np) {
		JsonTreeView->Items->Clear();
		np = AddJsonNode(nullptr, L"JSON", val);
	}

	if (!val) return;

	UnicodeString tmp;
	if (TJSONObject *obj = dynamic_cast<TJSONObject*>(val)) {
		for (int i=0; i<obj->Count; i++) {
			TJSONPair *pair = obj->Pairs[i];
			if (!pair || !pair->JsonString || !pair->JsonValue) continue;

			if (dynamic_cast<TJSONObject*>(pair->JsonValue)
				|| dynamic_cast<TJSONArray*>(pair->JsonValue)) {
				TTreeNode *sp = AddJsonNode(
					np, pair->JsonString->Value(), pair->JsonValue, pair);
				AssignJsonView(pair->JsonValue, sp);
			}
			else {
				tmp.sprintf(L"%s:%s", pair->JsonString->Value().c_str(),
					get_JsonValStr(pair->JsonValue).c_str());
				AddJsonNode(np, tmp, pair->JsonValue, pair);
			}
		}
	}
	else if (TJSONArray *ary = dynamic_cast<TJSONArray*>(val)) {
		for (int i=0; i<ary->Count; i++) {
			TJSONValue *itm = ary->Items[i];
			if (!itm) {
				tmp.sprintf(L"[%u]:null", i);
				AddJsonNode(np, tmp, nullptr, nullptr, L"null");
			}
			else if (dynamic_cast<TJSONObject*>(itm) || dynamic_cast<TJSONArray*>(itm)) {
				tmp.sprintf(L"[%u]", i);
				TTreeNode *sp = AddJsonNode(np, tmp, itm);
				AssignJsonView(itm, sp);
			}
			else {
				tmp.sprintf(L"[%u]:%s", i, get_JsonValStr(itm).c_str());
				AddJsonNode(np, tmp, itm);
			}
		}
	}
	else {
		tmp.sprintf(L"%s:%s", val->Value().c_str(), get_JsonValStr(val).c_str());
		AddJsonNode(np, tmp, val);
	}
}

//---------------------------------------------------------------------------
//ViewBusy プロパティ
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::SetViewBusy(bool Value)
{
	FViewBusy = Value;

	if (Value) {
		cursor_HourGlass();
		StatusBar1->Panels->Items[0]->Text = L"処理中...";	StatusBar1->Repaint();
	}
	else {
		StatusBar1->Panels->Items[0]->Text = GetJsonPath();
		cursor_Default();
	}
}

//---------------------------------------------------------------------------
//項目の文字列を取得
//---------------------------------------------------------------------------
UnicodeString __fastcall TJsonViewer::GetTreeViewText(
	TTreeNode *Node,
	bool is_json)	//JSON文字列を取得	(default = false)
{
	if (!Node) Node = JsonTreeView->Selected;
	if (!Node) return EmptyStr;
	JsonNodeData *data = static_cast<JsonNodeData*>(Node->Data);
	if (!is_json) return Node->Text;
	if (!data) return EmptyStr;
	if (!data->LiteralJson.IsEmpty()) return data->LiteralJson;
	if (data->Pair) return data->Pair->ToJSON();
	return data->Value? data->Value->ToJSON() : EmptyStr;
}

//---------------------------------------------------------------------------
//ノードのパスを取得
//---------------------------------------------------------------------------
UnicodeString __fastcall TJsonViewer::GetJsonPath(TTreeNode *Node)
{
	UnicodeString ret_str;
	if (!Node) Node = JsonTreeView->Selected;
	if (Node) {
		while (Node && Node->Level>=0) {
			UnicodeString s = (Node->Level==0)? UnicodeString(L"$") : get_tkn(GetTreeViewText(Node), L':');
			if (Node->Level>0 && (!StartsStr(L'[', s) || !EndsStr(L']', s))) s.Insert(L".", 1);
			ret_str.Insert(s, 1);
			Node = Node->Parent;
		}
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//ノードが検索語にマッチするか?
//---------------------------------------------------------------------------
bool __fastcall TJsonViewer::MatchNode(TTreeNode *Node)
{
	if (isJsonErr || !Node) return false;

	UnicodeString lbuf = GetTreeViewText(Node);
	UnicodeString s;
	if (Node->Count>0) {
		if (NamCheckBox->Checked) s = lbuf;
	}
	else {
		s = (NamCheckBox->Checked && ValCheckBox->Checked)? lbuf:
			NamCheckBox->Checked? get_tkn(lbuf, L':') :
			ValCheckBox->Checked? get_tkn_r(lbuf, L':') : EmptyStr;
	}

	return ContainsText(s, FindEdit->Text);
}

//---------------------------------------------------------------------------
//リストビューの描画
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::JsonTreeViewCustomDrawItem(TCustomTreeView *Sender, TTreeNode *Node,
	TCustomDrawState State, bool &DefaultDraw)
{
	DefaultDraw = false;

	if (ViewBusy) return;

	TRect rc_t = Node->DisplayRect(true);
	if (rc_t.Left==0 || rc_t.Width()<=0 || rc_t.Height()<=0) return;
	TRect rc_s = Node->DisplayRect(false);
	if (rc_s.Width()<=0 || rc_s.Height()<=0) return;
	//※スケーリングの異なるモニタ間での移動時に、異常値になる場合があることへの対策

	TTreeView *vp = JsonTreeView;
	TCanvas *cv   = vp->Canvas;
	cv->Brush->Color = Node->Selected? col_selItem : get_ListBgCol();
	cv->FillRect(rc_s);

	//テキスト
	UnicodeString lbuf = Node->Text;

	//※Sender->Canvas だとフォント色を途中で変更しても効かないようなので一旦バッファに描画
	auto tmp_bmp = std::make_unique<Graphics::TBitmap>();
	tmp_bmp->SetSize(cv->TextWidth(lbuf + (lbuf.Pos(L':')? L" " : L"")) + SCALED_THIS(4), rc_t.Height());

	TCanvas *tmp_cv = tmp_bmp->Canvas;
	TRect    tmp_rc	= Rect(0, 0, tmp_bmp->Width, tmp_bmp->Height);
	tmp_cv->Font->Assign(vp->Font);
	tmp_cv->Brush->Color = Node->Selected? col_selItem : get_ListBgCol();
	tmp_cv->FillRect(tmp_rc);

	bool is_selfg = (Node->Selected && col_fgSelItem!=col_None);

	//エラー
	if (GetTreeViewText(Node, true).IsEmpty()) {
		tmp_cv->Font->Color = col_Error;
		tmp_cv->TextOut(0, 0, lbuf);
	}
	//ノード
	else if (Node->Count>0) {
		int xp = 0;
		//名前
		tmp_cv->Font->Color = is_selfg? col_fgSelItem : col_Reserved;
		tmp_cv->TextOut(xp, 0, lbuf);
	}
	//ペア
	else if (Node->Count==0) {
		int xp = 0;
		//名前
		TColor fg = is_selfg? col_fgSelItem : col_Reserved;
		out_TextEx(tmp_cv, xp, 0, get_tkn(lbuf, L':'), fg, col_None, 0);
		//:
		fg = is_selfg? col_fgSelItem : col_Symbol;
		out_TextEx(tmp_cv, xp, 0, L": ", fg, col_None, 0);
		//値
		UnicodeString vstr = get_tkn_r(lbuf, L':');
		fg = is_selfg? col_fgSelItem :
				(StartsStr(L"\"http", vstr) && TRegEx::Match(vstr, URL_MATCH_PTN).Success)? col_URL :
				is_quot(vstr)? col_Strings : col_Numeric;
		out_TextEx(tmp_cv, xp, 0, vstr, fg, col_None, 0);
	}

	if (State.Contains(cdsSelected)) tmp_cv->DrawFocusRect(tmp_rc);
	//描画
	cv->Draw(rc_t.Left, rc_t.Top, tmp_bmp.get());

	//横スクロール位置を取得
	int scr_p = 0;
	SCROLLINFO si = {sizeof(SCROLLINFO), SIF_TRACKPOS};
	if (::GetScrollInfo(vp->Handle, SB_HORZ, &si)) scr_p = si.nTrackPos;

	//親ライン
	cv->Pen->Style = psSolid;
	cv->Pen->Width = SCALED_THIS(1);
	cv->Pen->Color = col_HR;
	rc_s.Right = rc_t.Left;
	int l_ofs  = rc_s.Left + SCALED_THIS(11);
	TTreeNode *pp = Node->Parent;
	while (pp) {
		if (pp->getNextSibling()) {
			int xl = vp->Indent * pp->Level + l_ofs - scr_p;
			if (xl>=0) {
				cv->MoveTo(xl, rc_s.Top);
				cv->LineTo(xl, rc_s.Bottom);
			}
		}
		if (pp->Level==0) break;
		pp = pp->Parent;
	}

	//プラス/マイナスボタン
	if (Node->HasChildren) {
		cv->Pen->Color	 = col_HR;
		cv->Brush->Color = col_HR;
		int w_btn = SCALED_THIS(11);	//ボタンサイズ
		int xp = rc_s.Right - SCALED_THIS(16);
		int yp = rc_s.Top + (rc_s.Height() - w_btn)/2;
		if ((xp + w_btn)>=0) {
			int s_2 = SCALED_THIS(2);
			//枠
			cv->FrameRect(Rect (xp, yp, xp + w_btn, yp + w_btn));
			//横棒
			cv->MoveTo(xp + s_2, yp + w_btn/2);
			cv->LineTo(xp + w_btn - s_2, yp + w_btn/2);
			//縦棒
			if (!Node->Expanded) {
				cv->MoveTo(xp + w_btn/2, yp + s_2);
				cv->LineTo(xp + w_btn/2, yp + w_btn - s_2);
			}
		}
	}
	//子ライン
	else if (Node->Level>0) {
		cv->Pen->Color = col_HR;
		int xl = vp->Indent * Node->Level + l_ofs - scr_p;
		int x2 = xl + SCALED_THIS(8);
		if (x2>=0) {
			if (Node->getNextSibling()) {
				cv->MoveTo(xl, rc_s.Top);
				cv->LineTo(xl, rc_s.Bottom);
				cv->MoveTo(xl, rc_s.Top + rc_s.Height()/2);
				cv->LineTo(x2, rc_s.Top + rc_s.Height()/2);
			}
			else {
				cv->MoveTo(xl, rc_s.Top);
				cv->LineTo(xl, rc_s.Top + rc_s.Height()/2);
				cv->LineTo(x2, rc_s.Top + rc_s.Height()/2);
			}
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::JsonTreeViewChange(TObject *Sender, TTreeNode *Node)
{
	StatusBar1->Panels->Items[0]->Text = !ErrMsg.IsEmpty()? ErrMsg : GetJsonPath(Node);
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::JsonTreeViewHint(TObject *Sender, TTreeNode * const Node, UnicodeString &Hint)
{
	Hint = EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::JsonTreeViewDeletion(TObject *Sender, TTreeNode *Node)
{
	delete static_cast<JsonNodeData*>(Node->Data);
}

//---------------------------------------------------------------------------
//ステータスバーの描画
//---------------------------------------------------------------------------
//すべて展開
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::ExpandItemClick(TObject *Sender)
{
	ViewBusy = true;
	JsonTreeView->LockDrawing();
	try {
		JsonTreeView->FullExpand();
		JsonTreeView->TopItem = JsonTreeView->Items->GetFirstNode();
	}
	__finally {
		JsonTreeView->UnlockDrawing();
		ViewBusy = false;
	}
}
//---------------------------------------------------------------------------
//すべて畳む
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::CollapseItemClick(TObject *Sender)
{
	ViewBusy = true;
	JsonTreeView->LockDrawing();
	try {
		JsonTreeView->FullCollapse();
	}
	__finally {
		JsonTreeView->UnlockDrawing();
		ViewBusy = false;
	}
}
//---------------------------------------------------------------------------
//コピー
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::CopyActionExecute(TObject *Sender)
{
	copy_to_Clipboard(GetTreeViewText());
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::CopyActionUpdate(TObject *Sender)
{
	static_cast<TAction*>(Sender)->Enabled = !GetTreeViewText(JsonTreeView->Selected).IsEmpty();
}

//---------------------------------------------------------------------------
//JSON文字列をコピー
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::CopyJsonActionExecute(TObject *Sender)
{
	copy_to_Clipboard(GetTreeViewText(JsonTreeView->Selected, true));
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::CopyJsonActionUpdate(TObject *Sender)
{
	static_cast<TAction*>(Sender)->Enabled = !GetTreeViewText(JsonTreeView->Selected, true).IsEmpty();
}

//---------------------------------------------------------------------------
//パス式をコピー
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::CopyJsonPathActionExecute(TObject *Sender)
{
	copy_to_Clipboard(GetJsonPath(JsonTreeView->Selected));
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::CopyJsonPathActionUpdate(TObject *Sender)
{
	static_cast<TAction*>(Sender)->Enabled = !isJsonErr && JsonTreeView->Selected;
}
//---------------------------------------------------------------------------
//全体を整形してコピー
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::CopyFormatActionExecute(TObject *Sender)
{
	auto lst = std::make_unique<TStringList>();
	std::unique_ptr<TJSONValue> json(TJSONObject::ParseJSONValue(OrgText));
	format_Json(json.get(), lst.get());
	copy_to_Clipboard(lst->Text);
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::CopyFormatActionUpdate(TObject *Sender)
{
	static_cast<TAction*>(Sender)->Enabled = !isJsonErr && !OrgText.IsEmpty();
}

//---------------------------------------------------------------------------
//URLを開く
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::OpenUrlActionExecute(TObject *Sender)
{
	if (JsonTreeView->Selected) Execute_ex(extract_URL(exclude_quot(get_tkn_r(GetTreeViewText(), L':'))));
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::OpenUrlActionUpdate(TObject *Sender)
{
	UnicodeString vstr = exclude_quot(get_tkn_r(GetTreeViewText(), L':'));
	static_cast<TAction*>(Sender)->Enabled =
		(vstr.Pos(L"://") && TRegEx::Match(vstr, L"^" URL_MATCH_PTN).Success);
}
//---------------------------------------------------------------------------
//エラー行をエディタで開く
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::EditErrActionExecute(TObject *Sender)
{
	if (!open_by_TextEditor(FileName, ErrLine)) msgbox_ERR(GlobalErrMsg);
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::EditErrActionUpdate(TObject *Sender)
{
	TAction *ap = static_cast<TAction*>(Sender);
	ap->Visible = !FileName.IsEmpty();
	ap->Enabled = isJsonErr && ap->Visible;
}

//---------------------------------------------------------------------------
//下方向に検索
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::FindDownActionExecute(TObject *Sender)
{
	if (!FindEdit->Text.IsEmpty()) {
		bool found = false;
		TTreeNode *sp = JsonTreeView->Selected;
		sp = sp? sp->GetNext() : JsonTreeView->Items->GetFirstNode();
		while (sp && !found) {
			found = MatchNode(sp);
			if (!found) sp = sp->GetNext();
		}
		if (found) JsonTreeView->Selected = sp; else beep_Warn();
	}
}
//---------------------------------------------------------------------------
//上方向に検索
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::FindUpActionExecute(TObject *Sender)
{
	if (!FindEdit->Text.IsEmpty()) {
		bool found = false;
		TTreeNode *sp = JsonTreeView->Selected;
		sp = sp? sp->GetPrev() :
			(JsonTreeView->Items->Count>0
				? JsonTreeView->Items->Item[JsonTreeView->Items->Count - 1] : nullptr);
		while (sp && !found) {
			found = MatchNode(sp);
			if (!found) sp = sp->GetPrev();
		}
		if (found) JsonTreeView->Selected = sp; else beep_Warn();
	}
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::FindActionUpdate(TObject *Sender)
{
	TAction *ap = static_cast<TAction*>(Sender);
	ap->Enabled = !FindEdit->Text.IsEmpty() && (NamCheckBox->Checked || ValCheckBox->Checked);
}

//---------------------------------------------------------------------------
//展開
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::ExpandActionExecute(TObject *Sender)
{
	ViewBusy = true;
	JsonTreeView->LockDrawing();
	try {
		TTreeNode *sp = JsonTreeView->Selected;
		TTreeNode *sp0 = sp;
		while (sp) {
			sp->Expanded = true;
			sp = sp->GetNext();
			if (!sp || sp->Level<=sp0->Level) break;
		}
	}
	__finally {
		JsonTreeView->UnlockDrawing();
		ViewBusy = false;
	}
}
//---------------------------------------------------------------------------
//畳む
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::CollapseActionExecute(TObject *Sender)
{
	ViewBusy = true;
	JsonTreeView->LockDrawing();
	try {
		TTreeNode *sp = JsonTreeView->Selected;
		TTreeNode *sp0 = sp;
		while (sp) {
			sp->Expanded = false;
			sp = sp->GetNext();
			if (!sp || sp->Level<=sp0->Level) break;
		}
	}
	__finally {
		JsonTreeView->UnlockDrawing();
		ViewBusy = false;
	}
}

//---------------------------------------------------------------------------
//自動開閉
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::AutoActionExecute(TObject *Sender)
{
	TAction *ap = static_cast<TAction*>(Sender);
	ap->Checked = !ap->Checked;

	ViewBusy = true;
	try {
		JsonTreeView->AutoExpand = AutoCheckBox->Checked;
		JsonTreeView->SetFocus();
	}
	__finally {
		ViewBusy = false;
	}
}

//---------------------------------------------------------------------------
//キー操作
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::JsonTreeViewKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);
	UnicodeString cmd_V  = Key_to_CmdV(KeyStr);

	TTreeNode *sp = JsonTreeView->Selected;
	//移動
	if		(SameText(cmd_F, L"CursorDown") || SameText(cmd_V, L"CursorDown"))	perform_Key(JsonTreeView, VK_DOWN);
	else if (SameText(cmd_F, L"CursorUp")   || SameText(cmd_V, L"CursorUp"))		perform_Key(JsonTreeView, VK_UP);
	else if (SameText(cmd_F, L"PageDown")   || SameText(cmd_V, L"PageDown"))		perform_Key(JsonTreeView, VK_NEXT);
	else if (SameText(cmd_F, L"PageUp")	   || SameText(cmd_V, L"PageUp"))		perform_Key(JsonTreeView, VK_PRIOR);
	else if (SameText(cmd_F, L"CursorTop")  || SameText(cmd_V, L"TextTop"))		perform_Key(JsonTreeView, VK_HOME);
	else if (SameText(cmd_F, L"CursorEnd")  || SameText(cmd_V, L"TextEnd"))		perform_Key(JsonTreeView, VK_END);

	//開閉
	else if (equal_ENTER(KeyStr)) {
		if (sp) {
			if (sp->HasChildren) {
				if (sp->Expanded) {
					sp->Expanded = false;
				}
				else {
					TTreeNode *pp = sp->Parent;
					if (pp && JsonTreeView->AutoExpand) {
						ViewBusy = true;
						JsonTreeView->LockDrawing();
						try {
							for (int i=0; i<pp->Count; i++) {
								TTreeNode *ip = pp->Item[i];
								ip->Expanded = (ip==sp);
							}
						}
						__finally {
							JsonTreeView->UnlockDrawing();
							ViewBusy = false;
						}
					}
					else {
						sp->Expanded = true;
					}
				}
			}
			else OpenUrlAction->Execute();
		}
	}
	//検索
	else if (SameText(cmd_F, L"FindDown") || SameText(KeyStr, L"F3")) {
		FindDownAction->Execute();
	}
	else if (SameText(cmd_F, L"FindUp")) {
		FindUpAction->Execute();
	}
	else if (StartsText(L"IncSearch", cmd_F) || contained_wd_i(KeysStr_Filter, KeyStr)) {
		FindEdit->SetFocus();
	}
	//閉じる
	else if (SameText(cmd_F, L"ReturnList")) {
		ModalResult = mrCancel;
	}
	else return;

	ClearKeyBuff(true);
	KeyHandled = true;
	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::JsonTreeViewKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (_istalnum(Key) || Key==VK_SPACE || Key==VK_RETURN || KeyHandled) {
		KeyHandled = false;
		Key = 0;
	}
}

//---------------------------------------------------------------------------
void __fastcall TJsonViewer::FindEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);

	if		(equal_UP(KeyStr))	 FindUpAction->Execute();
	else if (equal_DOWN(KeyStr)) FindDownAction->Execute();
	else if (contained_wd_i(KeysStr_ToList, KeyStr)) JsonTreeView->SetFocus();
	else return;

	KeyHandled = true;
	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TJsonViewer::FindEditKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (KeyHandled || Key==VK_RETURN || Key==VK_ESCAPE) {
		KeyHandled = false;
		Key = 0;
	}
}
//---------------------------------------------------------------------------

