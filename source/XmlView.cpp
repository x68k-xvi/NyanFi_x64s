//----------------------------------------------------------------------//
// NyanFi																//
//  XMLビューア															//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "XmlView.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TXmlViewer *XmlViewer = nullptr;

//---------------------------------------------------------------------------
__fastcall TXmlViewer::TXmlViewer(TComponent* Owner)
	: TForm(Owner),
	  FViewBusy(false),
	  ViewMode(0),
	  XmlnsList(std::make_unique<TStringList>()),
	  DrawBitmap(std::make_unique<Graphics::TBitmap>()),
	  KeyHandled(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::FormCreate(TObject *Sender)
{
	ViewMode   = 0;
	FViewBusy  = false;
	KeyHandled = false;
}
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this);

	ViewMode			  = IniFile->ReadIntGen(L"XmlViewViewMode",	2);
	if (ViewMode<0 || ViewMode>2) ViewMode = 2;
	AutoCheckBox->Checked = IniFile->ReadBoolGen(L"XmlViewAutoExp");
	NamCheckBox->Checked  = IniFile->ReadBoolGen(L"XmlViewFindName",	true);
	AtrCheckBox->Checked  = IniFile->ReadBoolGen(L"XmlViewFindAttr",	true);
	ValCheckBox->Checked  = IniFile->ReadBoolGen(L"XmlViewFindVal",		true);

	XmlTreeView->Items->Clear();
	XmlTreeView->Color = get_ListBgCol();

	AssignScaledFont(XmlTreeView, ListFont);
	AssignScaledFont(StatusBar1, SttBarFont);

	Caption = yen_to_delimiter(FileName) + L" - XMLビューア";

	::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);
}
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::WmFormShowed(TMessage &msg)
{
	if (FileName.IsEmpty() || !Visible) return;

	Repaint();

	ErrMsg	 = EmptyStr;
	ViewBusy = true;
	bool drawing_locked = false;
	{
		struct TXmlViewCleanup {
			TXmlViewer *Viewer;
			const bool &DrawingLocked;
			~TXmlViewCleanup() {
				if (DrawingLocked) Viewer->XmlTreeView->UnlockDrawing();
				Viewer->ViewBusy = false;
			}
		} xmlViewCleanup = { this, drawing_locked };
		XmlTreeView->LockDrawing();
		drawing_locked = true;
		try {
			XmlTreeView->SetFocus();
			//XMLファイルの読み込み
			XMLDocument1->Options = XMLDocument1->Options >> doAutoPrefix;
			XMLDocument1->ParseOptions = XMLDocument1->ParseOptions >> poResolveExternals
				>> poValidateOnParse >> poAsyncLoad;
			XMLDocument1->LoadFromFile(FileName);

			//ルート要素で宣言された名前空間のリストを取得
			XmlnsList->Clear();
			_di_IXMLNode XMLNode = XMLDocument1->Node;
			if (!XMLNode) throw Exception(L"XMLルートノードを取得できません");
			_di_IXMLNodeList atrs = XMLNode->AttributeNodes;
			if (atrs) {
				const int attr_count = atrs->Count;
				for (int i=0; i<attr_count; i++) {
					_di_IXMLNode attr = atrs->Nodes[i];
					if (!attr || attr->Text.IsEmpty()) continue;
					const UnicodeString &name = attr->NodeName;
					if (name==L"xmlns" || StartsStr(L"xmlns:", name)) {
						XmlnsList->Add(UnicodeString().sprintf(L" %s=\"%s\"",
							attr->NodeName.c_str(), attr->Text.c_str()));
					}
				}
			}

			//ツリービューに割り当て
			AssignView(NULL, XMLNode);
			TTreeNode *TopNode = XmlTreeView->Items->GetFirstNode();
			if (!TopNode) throw Exception(L"表示可能なXMLノードがありません");
			TopNode->Selected  = true;
			TopNode->Expanded  = true;
		}
		catch (Exception &e) {
			ErrMsg = e.Message;
		}
		catch (...) {
			ErrMsg = LoadUsrMsg(USTR_FaildLoad);
		}
	}

	if (!ErrMsg.IsEmpty()) {
		XmlTreeView->Items->Clear();
		XmlTreeView->Items->AddChildObject(NULL, L"ERROR: " + LoadUsrMsg(USTR_FaildLoad), (void*)-1);
		msgbox_ERR(ErrMsg);
		StatusBar1->Panels->Items[0]->Text = ErrMsg;
	}
}

//---------------------------------------------------------------------------
void __fastcall TXmlViewer::FormClose(TObject *Sender, TCloseAction &Action)
{
	try {
		XMLDocument1->Active = false;
	}
	catch (...) {
	}
	XmlTreeView->Items->Clear();
	XmlnsList->Clear();
	FileName = EmptyStr;

	IniFile->SavePosInfo(this);
	IniFile->WriteIntGen(L"XmlViewViewMode",	ViewMode);
	IniFile->WriteBoolGen(L"XmlViewAutoExp",	AutoCheckBox);
	IniFile->WriteBoolGen(L"XmlViewFindName",	NamCheckBox);
	IniFile->WriteBoolGen(L"XmlViewFindAttr",	AtrCheckBox);
	IniFile->WriteBoolGen(L"XmlViewFindVal",	ValCheckBox);
}
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
//ViewBusy プロパティ
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::SetViewBusy(bool Value)
{
	FViewBusy = Value;

	if (Value) {
		cursor_HourGlass();
		StatusBar1->Panels->Items[0]->Text = L"処理中...";	StatusBar1->Repaint();
	}
	else {
		StatusBar1->Panels->Items[0]->Text = GetXPath();
		cursor_Default();
	}
}

//---------------------------------------------------------------------------
//ツリービューに割り当て
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::AssignView(TTreeNode *TreeNode, _di_IXMLNode XMLNode, int Depth)
{
	if (!XMLNode) return;
	if (Depth>512) throw Exception(L"XMLの階層が深すぎます");

	TTreeNode *Node;

	if (XMLNode->NodeType==ntText) {
		//値
		Node = XmlTreeView->Items->AddChildObject(TreeNode, XMLNode->NodeValue, (void*)0);	//0=値
		Node->ImageIndex	= 0;
		Node->SelectedIndex = 0;
	}
	else {
		UnicodeString lbuf;
		//ノード名/属性モード
		if (ViewMode<2) {
			//名前
			lbuf = XMLNode->NodeName;
			//属性
			if (ViewMode==1) {
				_di_IXMLNodeList atrs = XMLNode->AttributeNodes;
				if (atrs && atrs->Count>0) {
					for (int i=0; i<atrs->Count; i++) {
						_di_IXMLNode attr = atrs->Nodes[i];
						if (attr) lbuf.cat_sprintf(L" [%s=%s]", attr->NodeName.c_str(), attr->Text.c_str());
					}
				}
			}
		}
		//XMLモード
		else {
			if (!TreeNode) {
				lbuf = XMLNode->NodeName;
			}
			else {
				lbuf = get_tkn(XMLNode->XML, L"\r\n");
				if (lbuf.Pos(L'>')) lbuf = get_tkn(lbuf, L'>') + L">";
				//不要な xmlns を削除
				if (XmlnsList->Count>0 && TreeNode && TreeNode->Level>0) {
					for (int i=0; i<XmlnsList->Count; i++)
						lbuf = ReplaceStr(lbuf, XmlnsList->Strings[i], EmptyStr);
				}
			}
		}

		Node = XmlTreeView->Items->AddChildObject(TreeNode, lbuf, (void*)1);	//1=ノード
		Node->ImageIndex	= 1;
		Node->SelectedIndex = 1;
	}

	_di_IXMLNodeList child_nodes = XMLNode->ChildNodes;
	if (!child_nodes) return;
	const int child_count = child_nodes->Count;
	for (int i=0; i<child_count; i++)
		AssignView(Node, child_nodes->Nodes[i], Depth + 1);
}

//---------------------------------------------------------------------------
//ノードのパスを取得
//---------------------------------------------------------------------------
UnicodeString __fastcall TXmlViewer::GetXPath(TTreeNode *Node)
{
	UnicodeString ret_str;
	if (!Node) Node = XmlTreeView->Selected;
	if (Node) {
		if (!Node->HasChildren) Node = Node->Parent;
		while (Node && Node->Level>0) {
			UnicodeString nnam = Node->Text;
			if (ViewMode==2) {
				remove_top_s(nnam, L'<');
				remove_end_s(nnam, L'>');
				nnam = get_tkn(nnam, L' ');
			}
			else {
				nnam = get_tkn(nnam, L" [");
			}
			ret_str.Insert(L"/" + nnam, 1);
			Node = Node->Parent;
		}
	}
	return ret_str;
}
//---------------------------------------------------------------------------
//指定パスのXMLソースを取得
//---------------------------------------------------------------------------
UnicodeString __fastcall TXmlViewer::GetXmlStr()
{
	UnicodeString ret_str;
	TTreeNode *sp = XmlTreeView->Selected;
	if (sp) {
		UnicodeString xpath = GetXPath(sp);
		remove_top_s(xpath, L'/');
		TStringDynArray p_buf = SplitString(xpath, L"/");

		_di_IXMLNode XMLNode = XMLDocument1->Node;
		for (int i=0; i<p_buf.Length && XMLNode; i++) XMLNode = XMLNode->ChildNodes->FindNode(p_buf[i]);
		if (XMLNode) {
			ret_str = XMLNode->XML;
			//不要な xmlns を削除
			if (XmlnsList->Count>0 && p_buf.Length>1) {
				for (int i=0; i<XmlnsList->Count; i++) ret_str = ReplaceStr(ret_str, XmlnsList->Strings[i], EmptyStr);
			}
		}
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//ノードが検索語にマッチするか?
//---------------------------------------------------------------------------
bool __fastcall TXmlViewer::MatchNode(TTreeNode *Node)
{
	if (!Node) return false;

	UnicodeString lbuf = Node->Text;
	UnicodeString s;
	//ノード
	if ((NativeInt)Node->Data==1) {
		if (NamCheckBox->Checked) {
			if (ViewMode==2)
				s = get_tkn(lbuf, L' ');
			else
				s = get_tkn(lbuf, L" [");
		}
		if (AtrCheckBox->Checked) {
			if (ViewMode==2)
				s += get_tkn_r(lbuf, L' ');
			else
				s.cat_sprintf(L" %s", get_tkn_r(lbuf, L" [").c_str());
		}
	}
	//値
	else {
		if (ValCheckBox->Checked) s += lbuf;
	}

	return ContainsText(s, FindEdit->Text);
}

//---------------------------------------------------------------------------
//リストビューの描画
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::XmlTreeViewCustomDrawItem(TCustomTreeView *Sender, TTreeNode *Node,
	TCustomDrawState State, bool &DefaultDraw)
{
	DefaultDraw = false;

	if (ViewBusy || !Node) return;

	TRect rc_t = Node->DisplayRect(true);
	if (rc_t.Left==0 || rc_t.Width()<=0 || rc_t.Height()<=0) return;
	TRect rc_s = Node->DisplayRect(false);
	if (rc_s.Width()<=0 || rc_s.Height()<=0) return;
	//※スケーリングの異なるモニタ間での移動時に、異常値になる場合があることへの対策

	TTreeView *vp = XmlTreeView;
	TCanvas *cv   = vp->Canvas;
	const TColor background_color = Node->Selected? col_selItem : get_ListBgCol();
	cv->Brush->Color = background_color;
	cv->FillRect(rc_s);

	//テキスト
	UnicodeString lbuf = Node->Text;

	//※Sender->Canvas だとフォント色を途中で変更しても効かないようなので一旦バッファに描画
	Graphics::TBitmap *tmp_bmp = DrawBitmap.get();
	if (!tmp_bmp) return;
	int padding = SCALED_THIS(4);
	int text_width = cv->TextWidth(lbuf);
	if (text_width<0 || padding<0) return;
	int bmp_width = (text_width>32767-padding)? 32767 : text_width + padding;
	if (bmp_width<=0) return;
	tmp_bmp->SetSize(bmp_width, rc_t.Height());

	TCanvas *tmp_cv = tmp_bmp->Canvas;
	TRect    tmp_rc	= Rect(0, 0, tmp_bmp->Width, tmp_bmp->Height);
	tmp_cv->Font->Assign(vp->Font);
	tmp_cv->Brush->Color = background_color;
	tmp_cv->FillRect(tmp_rc);

	bool is_selfg = (Node->Selected && col_fgSelItem!=col_None);

	NativeInt ntyp = (NativeInt)Node->Data;
	//ノード
	if (ntyp==1) {
		int xp = 0;
		//ノード名/属性モード
		if (ViewMode<2) {
			//名前
			tmp_cv->Font->Color = is_selfg? col_fgSelItem : col_Reserved;
			UnicodeString nnam = split_tkn(lbuf, L' ');
			tmp_cv->TextOut(xp, 0, nnam);
			//属性
			if (!lbuf.IsEmpty()) {
				xp += tmp_cv->TextWidth(nnam);
				lbuf.Insert(L" ", 1);
				bool pre_eq = true;
				TColor fg = col_Reserved;
				UnicodeString s;
				for (int i=1; i<=lbuf.Length(); i++) {
					WideChar c = lbuf[i];
					bool is_eq = (pre_eq && c==L'=');
					if (is_eq) pre_eq = false; else if (c==L'[') pre_eq = true;
					TColor col = (c==L'[' || c==L']' || is_eq)? col_Symbol: !pre_eq? col_Strings : col_Reserved;
					if (fg!=col) {
						tmp_cv->Font->Color = is_selfg? col_fgSelItem : fg;
						tmp_cv->TextOut(xp, 0, s);
						xp += tmp_cv->TextWidth(s);
						s = EmptyStr;
						fg = col;
					}
					s += c;
				}
				if (!s.IsEmpty()) {
					tmp_cv->Font->Color = is_selfg? col_fgSelItem : fg;
					tmp_cv->TextOut(xp, 0, s);
				}
			}
		}
		//XMLモード
		else {
			//コメント
			if (StartsStr(L"<!--", lbuf)) {
				tmp_cv->Font->Color = is_selfg? col_fgSelItem : col_Comment;
				tmp_cv->TextOut(xp, 0, lbuf);
			}
			else {
				//名前
				bool in_qt	= false;
				TColor fg = col_Reserved;
				UnicodeString s;
				for (int i=1; i<=lbuf.Length(); i++) {
					WideChar c = lbuf[i];
					TColor col;
					if (c==L'\"') {
						col = col_Strings;	in_qt = !in_qt;
					}
					else if (in_qt) {
						col = col_Strings;
					}
					else {
						col = (c==L'<' || c==L'>' || c==L'/' || c==L'=')? col_Symbol: col_Reserved;
					}

					if (fg!=col) {
						tmp_cv->Font->Color = is_selfg? col_fgSelItem : fg;
						tmp_cv->TextOut(xp, 0, s);
						xp += tmp_cv->TextWidth(s);
						s = EmptyStr;
						fg = col;
					}
					s += c;
				}
	
				if (!s.IsEmpty()) {
					tmp_cv->Font->Color = is_selfg? col_fgSelItem : fg;
					tmp_cv->TextOut(xp, 0, s);
				}
			}
		}
	}
	//値
	else if (ntyp==0) {
		tmp_cv->Font->Color = is_selfg? col_fgSelItem :
					(StartsStr(L"http", lbuf) && TRegEx::Match(lbuf, URL_MATCH_PTN).Success)? col_URL : get_ListFgCol();
		tmp_cv->TextOut(0, 0, lbuf);
	}
	//エラー
	else {
		tmp_cv->Font->Color = col_Error;
		tmp_cv->TextOut(0, 0, lbuf);
	}

	if (State.Contains(cdsSelected)) tmp_cv->DrawFocusRect(tmp_rc);
	//描画
	cv->Draw(rc_t.Left, rc_t.Top, tmp_bmp);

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
			int xl = XmlTreeView->Indent * pp->Level + l_ofs - scr_p;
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
		int xl = XmlTreeView->Indent * Node->Level + l_ofs - scr_p;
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
void __fastcall TXmlViewer::XmlTreeViewChange(TObject *Sender, TTreeNode *Node)
{
	StatusBar1->Panels->Items[0]->Text = !ErrMsg.IsEmpty()? ErrMsg : GetXPath(Node);
}
//---------------------------------------------------------------------------
//キー操作
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::XmlTreeViewKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);
	UnicodeString cmd_V  = Key_to_CmdV(KeyStr);

	TTreeNode *sp = XmlTreeView->Selected;
	//移動
	if		(SameText(cmd_F, L"CursorDown") || SameText(cmd_V, L"CursorDown"))	perform_Key(XmlTreeView, VK_DOWN);
	else if (SameText(cmd_F, L"CursorUp")   || SameText(cmd_V, L"CursorUp"))	perform_Key(XmlTreeView, VK_UP);
	else if (SameText(cmd_F, L"PageDown")   || SameText(cmd_V, L"PageDown"))	perform_Key(XmlTreeView, VK_NEXT);
	else if (SameText(cmd_F, L"PageUp")	   || SameText(cmd_V, L"PageUp"))		perform_Key(XmlTreeView, VK_PRIOR);
	else if (SameText(cmd_F, L"CursorTop")  || SameText(cmd_V, L"TextTop"))		perform_Key(XmlTreeView, VK_HOME);
	else if (SameText(cmd_F, L"CursorEnd")  || SameText(cmd_V, L"TextEnd"))		perform_Key(XmlTreeView, VK_END);

	//開閉
	else if (equal_ENTER(KeyStr)) {
		if (sp) {
			if (sp->HasChildren) {
				if (sp->Expanded) {
					sp->Expanded = false;
				}
				else {
					TTreeNode *pp = sp->Parent;
					if (pp && XmlTreeView->AutoExpand) {
						ViewBusy = true;
						bool drawing_locked = false;
						try {
							XmlTreeView->LockDrawing();
							drawing_locked = true;
							for (int i=0; i<pp->Count; i++) {
								TTreeNode *ip = pp->Item[i];
								if (ip) ip->Expanded = (ip==sp);
							}
						}
						__finally {
							if (drawing_locked) XmlTreeView->UnlockDrawing();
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
	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::XmlTreeViewKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (_istalnum(Key) || Key==VK_SPACE || Key==VK_RETURN || is_KeyDown(VK_CONTROL)) Key = 0;
}

//---------------------------------------------------------------------------
void __fastcall TXmlViewer::XmlTreeViewHint(TObject *Sender, TTreeNode * const Node, UnicodeString &Hint)
{
	Hint = EmptyStr;
}
//---------------------------------------------------------------------------
//すべて展開
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::ExpandItemClick(TObject *Sender)
{
	ViewBusy = true;
	bool drawing_locked = false;
	try {
		XmlTreeView->LockDrawing();
		drawing_locked = true;
		XmlTreeView->FullExpand();
		XmlTreeView->TopItem = XmlTreeView->Items->GetFirstNode();
	}
	__finally {
		if (drawing_locked) XmlTreeView->UnlockDrawing();
		ViewBusy = false;
	}
}
//---------------------------------------------------------------------------
//すべて畳む
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::CollapseItemClick(TObject *Sender)
{
	ViewBusy = true;
	bool drawing_locked = false;
	try {
		XmlTreeView->LockDrawing();
		drawing_locked = true;
		XmlTreeView->FullCollapse();
	}
	__finally {
		if (drawing_locked) XmlTreeView->UnlockDrawing();
		ViewBusy = false;
	}
}
//---------------------------------------------------------------------------
//コピー
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::CopyActionExecute(TObject *Sender)
{
	TTreeNode *sp = XmlTreeView->Selected;
	if (sp) copy_to_Clipboard(sp->Text);
}
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::CopyActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = Active && XmlTreeView->Selected;
}

//---------------------------------------------------------------------------
//XMLソースをコピー
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::CopyXmlActionExecute(TObject *Sender)
{
	UnicodeString xml = GetXmlStr();
	copy_to_Clipboard(xml);
}
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::CopyXmlActionUpdate(TObject *Sender)
{
	TTreeNode *sp = XmlTreeView->Selected;
	((TAction*)Sender)->Enabled = (sp && sp->Level>0);
}

//---------------------------------------------------------------------------
//XPath をコピー
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::CopyXPathActionExecute(TObject *Sender)
{
	TTreeNode *sp = XmlTreeView->Selected;
	if (sp) copy_to_Clipboard(GetXPath(sp));
}
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::CopyXPathActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = XmlTreeView->Selected;
}

//---------------------------------------------------------------------------
//URLを開く
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::OpenUrlActionExecute(TObject *Sender)
{
	TTreeNode *sp = XmlTreeView->Selected;
	if (sp && sp->Text.Pos(L"://") && TRegEx::Match(sp->Text, L"^" URL_MATCH_PTN).Success)
		Execute_ex(extract_URL(sp->Text));
}
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::OpenUrlActionUpdate(TObject *Sender)
{
	TTreeNode *sp = XmlTreeView->Selected;
	((TAction*)Sender)->Enabled = (sp && sp->Text.Pos(L"://") && TRegEx::Match(sp->Text, L"^" URL_MATCH_PTN).Success);
}

//---------------------------------------------------------------------------
//表示モード
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::PopupMenu1Popup(TObject *Sender)
{
	ViewMode0Item->Checked = ViewMode==0;
	ViewMode1Item->Checked = ViewMode==1;
	ViewMode2Item->Checked = ViewMode==2;
}
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::ViewModeItemClick(TObject *Sender)
{
	TMenuItem *item = dynamic_cast<TMenuItem*>(Sender);
	if (!item || item->Tag<0 || item->Tag>2 || !XMLDocument1->Node) return;
	ViewMode = item->Tag;

	ViewBusy = true;
	bool drawing_locked = false;
	try {
		XmlTreeView->LockDrawing();
		drawing_locked = true;
		XmlTreeView->Items->Clear();
		AssignView(NULL, XMLDocument1->Node);
		TTreeNode *TopNode = XmlTreeView->Items->GetFirstNode();
		if (TopNode) {
			TopNode->Selected = true;
			TopNode->Expanded = true;
		}
	}
	__finally {
		if (drawing_locked) XmlTreeView->UnlockDrawing();
		ViewBusy = false;
	}
}

//---------------------------------------------------------------------------
//下方向に検索
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::FindDownActionExecute(TObject *Sender)
{
	if (!FindEdit->Text.IsEmpty()) {
		if (XmlTreeView->Items->Count==0) return;
		bool found = false;
		TTreeNode *sp = XmlTreeView->Selected;
		sp = sp? sp->GetNext() : XmlTreeView->Items->GetFirstNode();
		while (sp && !found) {
			found = MatchNode(sp);
			if (!found) sp = sp->GetNext();
		}
		if (found) XmlTreeView->Selected = sp; else beep_Warn();
	}
}
//---------------------------------------------------------------------------
//上方向に検索
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::FindUpActionExecute(TObject *Sender)
{
	if (!FindEdit->Text.IsEmpty()) {
		if (XmlTreeView->Items->Count==0) return;
		bool found = false;
		TTreeNode *sp = XmlTreeView->Selected;
		sp = sp? sp->GetPrev() : XmlTreeView->Items->Item[XmlTreeView->Items->Count - 1];
		while (sp && !found) {
			found = MatchNode(sp);
			if (!found) sp = sp->GetPrev();
		}
		if (found) XmlTreeView->Selected = sp; else beep_Warn();
	}
}
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::FindActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	AtrCheckBox->Enabled = (ViewMode!=0);
	ap->Enabled = !FindEdit->Text.IsEmpty() &&
					(NamCheckBox->Checked || (AtrCheckBox->Enabled && AtrCheckBox->Checked) || ValCheckBox->Checked);
}

//---------------------------------------------------------------------------
//展開
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::ExpandActionExecute(TObject *Sender)
{
	ViewBusy = true;
	bool drawing_locked = false;
	try {
		XmlTreeView->LockDrawing();
		drawing_locked = true;
		TTreeNode *sp = XmlTreeView->Selected;
		TTreeNode *sp0 = sp;
		while (sp) {
			sp->Expanded = true;
			sp = sp->GetNext();
			if (!sp || sp->Level<=sp0->Level) break;
		}
	}
	__finally {
		if (drawing_locked) XmlTreeView->UnlockDrawing();
		ViewBusy = false;
	}
}
//---------------------------------------------------------------------------
//畳む
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::CollapseActionExecute(TObject *Sender)
{
	ViewBusy = true;
	bool drawing_locked = false;
	try {
		XmlTreeView->LockDrawing();
		drawing_locked = true;
		TTreeNode *sp = XmlTreeView->Selected;
		TTreeNode *sp0 = sp;
		while (sp) {
			sp->Expanded = false;
			sp = sp->GetNext();
			if (!sp || sp->Level<=sp0->Level) break;
		}
	}
	__finally {
		if (drawing_locked) XmlTreeView->UnlockDrawing();
		ViewBusy = false;
	}
}

//---------------------------------------------------------------------------
//自動開閉
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::AutoActionExecute(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = !ap->Checked;

	ViewBusy = true;
	try {
		XmlTreeView->AutoExpand = AutoCheckBox->Checked;
		XmlTreeView->SetFocus();
	}
	__finally {
		ViewBusy = false;
	}
}

//---------------------------------------------------------------------------
void __fastcall TXmlViewer::FindEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);

	if		(equal_UP(KeyStr))	 FindUpAction->Execute();
	else if (equal_DOWN(KeyStr)) FindDownAction->Execute();
	else if (contained_wd_i(KeysStr_ToList, KeyStr)) XmlTreeView->SetFocus();
	else return;

	KeyHandled = true;
	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TXmlViewer::FindEditKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (KeyHandled || Key==VK_RETURN || Key==VK_ESCAPE) {
		KeyHandled = false;
		Key = 0;
	}
}
//---------------------------------------------------------------------------

