//----------------------------------------------------------------------//
// NyanFi																//
//  文字情報															//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "ChInfFrm.h"
#include "char_info_data.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TCharInfoForm *CharInfoForm;

namespace
{
const wchar_t *GetUnicodeControlCharName(const unsigned int codePoint)
{
	struct ControlCharName {
		unsigned int CodePoint;
		const wchar_t *Name;
	};
	static const ControlCharName names[] = {
		{0x200b, L"ZERO WIDTH SPACE"}, {0x2060, L"WORD JOINER"}, {0xfeff, L"BOM / ZWNBSP"},
		{0x2066, L"LRI"}, {0x2067, L"RLI"}, {0x2068, L"FSI"}, {0x2069, L"PDI"},
		{0x200e, L"LRM"},  {0x200f, L"RLM"},  {0x200d, L"ZWJ"},  {0x200c, L"ZWNJ"},
		{0x202a, L"LRE"},  {0x202b, L"RLE"},  {0x202d, L"LRO"},  {0x202e, L"RLO"},
		{0x202c, L"PDF"},  {0x206e, L"NADS"}, {0x206f, L"NODS"}, {0x206b, L"ASS"},
		{0x206a, L"ISS"},  {0x206d, L"AAFS"}, {0x206c, L"IAFS"}
	};
	for (int i=0; i<static_cast<int>(sizeof(names)/sizeof(names[0])); i++) {
		if (codePoint==names[i].CodePoint) return names[i].Name;
	}
	return nullptr;
}
}

//---------------------------------------------------------------------------
__fastcall TCharInfoForm::TCharInfoForm(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::FormShow(TObject *Sender)
{
	IniFile->LoadPosInfo(this);
 if (!CopyCharacterItem) {
  const wchar_t *labels[]={L"文字だけをコピー",L"コードポイントをコピー",L"選択行をコピー"};
  for(int i=0;i<3;++i) {
   auto item=new TMenuItem(this); item->Caption=labels[i]; item->Tag=i; item->OnClick=CopyExtraClick;
   PopupMenu1->Items->Insert(i+1,item);
   if(i==0) CopyCharacterItem=item;
   else if(i==1) CopyCodePointItem=item;
   else CopyRowItem=item;
  }
 }
 HasLast=false;

	setup_Panel(FontNamePanel, Font);
	FontNamePanel->Visible = IniFile->ReadBoolGen(L"CharInfoShowFontName", true);
	Splitter1->MinSize = FontNamePanel->Height * 2;

	SetToolWinBorder(this);
	SamplePanel->Height  = std::max(IniFile->ReadScaledIntGen(L"CharInfoCharHeight", 180, this), Splitter1->MinSize);

	TListBox *lp = InfoListBox;
	lp->Color = get_InfBgCol();
	set_ListBoxItemHi(lp, FileInfFont);

	SetInfoHeight();
	ClientWidth  = get_CharWidth_Font(lp->Font, 41);	//***
	SamplePanel->Constraints->MaxHeight = ClientWidth;

	Splitter1->Color = get_SplitterCol();

	SetCharFont();
}
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::FormHide(TObject *Sender)
{
	IniFile->SavePosInfo(this);

	IniFile->WriteScaledIntGen(L"CharInfoCharHeight", SamplePanel->Height, this);
	IniFile->WriteBoolGen(L"CharInfoShowFontName",	 FontNamePanel->Visible);
}

//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::Splitter1Moved(TObject *Sender)
{
	SetCharFont();
	SetInfoHeight();
}
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::SetInfoHeight()
{
	// 実際の情報欄との差分で、枠・分割線・DPIに応じた余白も含める。
 const int horizontal = InfoListBox->ScrollWidth>InfoListBox->Width?
  get_SysMetricsForPPI(SM_CYHSCROLL,CurrentPPI):0;
 const int list_height=InfoListBox->ItemHeight*(std::max)(1,InfoListBox->Items->Count)
  + horizontal + SCALED_THIS(2);
 ClientHeight += list_height-InfoListBox->Height;
}

//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::SetCharFont()
{
	CharPanel->Font->Assign(CharInfFont);
	CharPanel->Font->Height = MulDiv(CharPanel->ClientHeight, 4, 5);
 auto canvas=std::make_unique<TControlCanvas>(); canvas->Control=CharPanel;
 canvas->Font->Assign(CharPanel->Font);
 int sample_width=canvas->TextWidth(CharPanel->Caption);
 if(sample_width>CharPanel->ClientWidth-SCALED_THIS(8) && sample_width>0)
  CharPanel->Font->Height=-(std::max)(1,MulDiv(abs(CharPanel->Font->Height),
   (std::max)(1,CharPanel->ClientWidth-SCALED_THIS(8)),sample_width));
	CharPanel->Font->Color	= col_fgChInf;
	CharPanel->Color		= col_bgChInf;

	FontNamePanel->Font->Color = col_fgChInf;
	FontNamePanel->Color	   = col_bgChInf;
	FontNamePanel->Caption	   = CharInfFont->Name;
}

//---------------------------------------------------------------------------
//表示を更新
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::UpdateChar(
	UnicodeString c,		//対象文字(サロゲートペア対応)
	UnicodeString inf)		//付加情報	(default = EmptyStr)
{
 if (HasLast && SameStr(c,CurrentChar) && SameStr(inf,LastInfo)) return;
 HasLast=true; CurrentChar=c; LastInfo=inf;
 UniCharName=NumRefHex=NumRefDec=CodePointText=RefInfo=EmptyStr;
 auto rows=std::make_unique<TStringList>();
 if (!inf.IsEmpty()) { RefInfo=inf; rows->AddObject(inf,(TObject*)(NativeInt)LBFLG_STD_FINF); }
 CharPanel->Caption=EmptyStr; CharPanel->Hint=EmptyStr;
 if (!c.IsEmpty()) {
  int uc=CharInfoData::CodePoint(c[1],c.Length()>1?c[2]:0);
  if (c.Length()>2 || (c.Length()==2 && !(c.IsLeadSurrogate(1) && c.IsTrailSurrogate(2)))) uc=-1;
  auto encode=[&](int cp,TBytes &bytes) {
   if(uc<0) return false;
   return CharInfoData::TryEncode(c,cp,bytes);
  };
  auto hex=[](const TBytes &bytes) {
   UnicodeString result;
   for(int i=0;i<bytes.Length;++i) { if(i) result+=L" "; result+=IntToHex(bytes[i],2); }
   return result;
  };
  TBytes sj,jis,euc,utf8;
  bool sj_ok=encode(932,sj), jis_ok=encode(50220,jis), euc_ok=encode(20932,euc);
  rows->Add(L" Shift_JIS: "+(sj_ok?hex(sj):UnicodeString(L"変換不可")));
  UnicodeString jis_text=jis_ok?hex(jis):UnicodeString(L"変換不可"), kuten=L"—",kind;
  if(jis_ok && jis.Length==8 && jis[0]==0x1b && jis[1]=='$' && (jis[2]=='B' || jis[2]=='@')) {
   int k=jis[3]-32,t=jis[4]-32;
   if(k>=1 && k<=94 && t>=1 && t<=94) {
    jis_text=IntToHex(jis[3],2)+L" "+IntToHex(jis[4],2);
    kuten.sprintf(L"%02d-%02d",k,t);
    if(k>=16 && k<=47) kind=L"第一水準漢字";
    else if(k>=48 && k<=84) kind=L"第二水準漢字";
    else kind=get_word_i_idx(L"|記号|記号|英数字|ひらがな|カタカナ|ギリシア文字|キリル文字|罫線素片",k);
   }
  }
  if(jis_ok && jis.Length==9 && jis[0]==0x1b && jis[1]=='$' && jis[2]=='(' && jis[3]=='D') {
   jis_text=IntToHex(jis[4],2)+L" "+IntToHex(jis[5],2)+L" (X0212)";
   kind=L"補助漢字";
  }
  UnicodeString sample=c;
  if(uc<0) {kind=L"不正なUTF-16 (単独サロゲートなど)";sample=L"[不正なUTF-16]";}
  else if(uc<=0x1f || uc==0x7f) {
   const wchar_t *names[]={L"NUL",L"SOH",L"STX",L"ETX",L"EOT",L"ENQ",L"ACK",L"BEL",L"BS",L"TAB",L"LF",L"VT",L"FF",L"CR",L"SO",L"SI",L"DLE",L"DC1",L"DC2",L"DC3",L"DC4",L"NAK",L"SYN",L"ETB",L"CAN",L"EM",L"SUB",L"ESC",L"FS",L"GS",L"RS",L"US"};
   UnicodeString name=uc==0x7f?UnicodeString(L"DEL"):UnicodeString(names[uc]);
   kind=L"制御文字 "+name; sample=L"["+name+L"]";
  } else if(uc>=0x80 && uc<=0x9f) {
   kind=L"制御文字 U+"+IntToHex(uc,4); sample=L"["+kind+L"]";
  } else if(uc==0x20 || uc==0x3000 || uc==0xa0) {
   kind=uc==0x20?L"半角空白":uc==0x3000?L"全角空白":L"改行しない空白 (NBSP)";
   sample=L"["+kind+L"]";
  } else {
   const wchar_t *name=GetUnicodeControlCharName(uc);
   if(name) {kind=L"制御文字 "+UnicodeString(name);sample=L"["+UnicodeString(name)+L"]";}
   else if(uc>=0xff61 && uc<=0xff9f) kind=L"半角カタカナ・句読点";
   else if(uc>=0x21 && uc<=0x7e) kind=isalnum(uc)?L"半角英数字":L"半角記号";
   else if(uc>0xffff) kind=L"サロゲートペア";
  }
  CharPanel->Caption=StringReplace(sample,L"&",L"&&",TReplaceFlags()<<rfReplaceAll);
  CharPanel->Hint=kind; CharPanel->ShowHint=true;
  rows->Add(L"       JIS: "+jis_text); rows->Add(L"      区点: "+kuten);
  rows->Add(L"      種類: "+(kind.IsEmpty()?UnicodeString(L"—"):kind));
  rows->Add(L"    EUC-JP: "+(euc_ok?hex(euc):UnicodeString(L"変換不可")));
  if(uc>=0) {
   CodePointText=L"U+"+IntToHex(uc,4);
   UniCharName.sprintf(uc>0xffff?L"\\U%08X":L"\\u%04X",uc);
   NumRefHex.sprintf(L"&#x%X;",uc); NumRefDec.sprintf(L"&#%u;",uc);
  }
  rows->Add(L"   Unicode: "+(uc>=0?CodePointText:UnicodeString(L"不正なコード値")));
  UnicodeString units;
  for(int i=1;i<=c.Length();++i) {if(i>1) units+=L" ";units+=IntToHex(c[i],4);}
  rows->Add(L"    UTF-16: "+units);
  rows->Add(L"     UTF-8: "+(encode(CP_UTF8,utf8)?hex(utf8):UnicodeString(L"変換不可")));
  rows->Add(L"  ブロック: "+(uc>=0?get_UnicodeBlockName(uc):UnicodeString(L"—")));
 } else if(inf.IsEmpty()) rows->AddObject(L" 対象の文字がありません",(TObject*)(NativeInt)LBFLG_STD_FINF);
 int selected=InfoListBox->ItemIndex;
 assign_InfListBox(InfoListBox,rows.get());
 InfoListBox->ItemIndex=(std::min)(selected,InfoListBox->Items->Count-1);
 int width=get_CharWidth_Font(InfoListBox->Font,41);
 for(int i=0;i<rows->Count;++i) width=(std::max)(width,InfoListBox->Canvas->TextWidth(rows->Strings[i])+SCALED_THIS(16));
 // フォームの幅とリストの幅は外枠の分だけ異なる。
 // 横バーが出ると最終行も押し出され、縦バーまで出てしまうため先に解除する。
 InfoListBox->ScrollWidth=0;
 const int frame_width=ClientWidth-InfoListBox->Width;
 ClientWidth=(std::min)(width+frame_width+SCALED_THIS(2),
  static_cast<int>(Monitor->WorkareaRect.Width()*9/10));
 InfoListBox->ScrollWidth=width>InfoListBox->Width?width:0;
 SetInfoHeight(); SetCharFont();
}
void __fastcall TCharInfoForm::FormKeyDown(TObject *Sender,WORD &Key,TShiftState Shift)
{
 if(Key==VK_ESCAPE) {Close();Key=0;}
 else if(Key==VK_F6) {
  if(Application->MainForm && Application->MainForm->CanFocus()) Application->MainForm->SetFocus();
  Key=0;
 } else if(Key=='C' && Shift.Contains(ssCtrl)) {CopyItemClick(Sender);Key=0;}
}
void __fastcall TCharInfoForm::CopyExtraClick(TObject *Sender)
{
 auto item=dynamic_cast<TMenuItem *>(Sender); if(!item) return;
 if(item->Tag==0 && !CurrentChar.IsEmpty() && CurrentChar.Pos(wchar_t(0))==0) copy_to_Clipboard(CurrentChar);
 else if(item->Tag==1 && !CodePointText.IsEmpty()) copy_to_Clipboard(CodePointText);
 else if(item->Tag==2 && InfoListBox->ItemIndex>=0) copy_to_Clipboard(InfoListBox->Items->Strings[InfoListBox->ItemIndex]);
}

//---------------------------------------------------------------------------
//情報の描画
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::InfoListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	if (Index<0 || Index>=lp->Items->Count) return;
	draw_InfListBox(lp, Rect, Index, State);
	if (Index==0 && ((NativeInt)lp->Items->Objects[Index] & LBFLG_STD_FINF)) draw_separateLine(lp->Canvas, Rect, 2);
}

//---------------------------------------------------------------------------
//右クリックメニュー
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::PopupMenu1Popup(TObject *Sender)
{
	CopyUniChNameItem->Enabled = !UniCharName.IsEmpty();
	NumRefDecItem->Enabled	   = !NumRefDec.IsEmpty();
	NumRefHexItem->Enabled	   = !NumRefHex.IsEmpty();
 if(CopyCharacterItem) {
  CopyCharacterItem->Enabled=!CurrentChar.IsEmpty() && CurrentChar.Pos(wchar_t(0))==0;
  CopyCodePointItem->Enabled=!CodePointText.IsEmpty();
  CopyRowItem->Enabled=InfoListBox->ItemIndex>=0;
 }
 CopyItem->Enabled=!CurrentChar.IsEmpty() || !RefInfo.IsEmpty();
	FontNameItem->Checked	   = FontNamePanel->Visible;
}

//---------------------------------------------------------------------------
//情報をコピー
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::CopyItemClick(TObject *Sender)
{
	auto i_lst = std::make_unique<TStringList>();
	i_lst->Add(CurrentChar.Pos(wchar_t(0))?UnicodeString(L"[NUL]"):CurrentChar);
	i_lst->AddStrings(InfoListBox->Items);
	copy_to_Clipboard(i_lst->Text);
}
//---------------------------------------------------------------------------
//ユニバーサル文字名をコピー
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::CopyUniChNameItemClick(TObject *Sender)
{
	copy_to_Clipboard(UniCharName);
}
//---------------------------------------------------------------------------
//数値文字参照(10進数)をコピー
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::NumRefDecItemClick(TObject *Sender)
{
	copy_to_Clipboard(NumRefDec);
}
//---------------------------------------------------------------------------
//数値文字参照(16進数)をコピー
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::NumRefHexItemClick(TObject *Sender)
{
	copy_to_Clipboard(NumRefHex);
}

//---------------------------------------------------------------------------
//フォントの変更
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::ChgFontItemClick(TObject *Sender)
{
	UserModule->FontDlg->Options.Clear();
	UserModule->FontDlg->Options << fdTrueTypeOnly;
	if (UserModule->FontDlgToFont(CharInfFont)) SetCharFont();
}
//---------------------------------------------------------------------------
//サンプルの配色を設定
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::SetColItemClick(TObject *Sender)
{
	int tag = ((TComponent*)Sender)->Tag;
	UserModule->ColorDlg->Color = (tag==0)? col_bgChInf : col_fgChInf;
	if (UserModule->ColorDlg->Execute()) {
		TColor col = UserModule->ColorDlg->Color;
		((tag==0)? col_bgChInf : col_fgChInf) = col;
		ColorList->Values[(tag==0)? L"bgChInf" : L"fgChInf"] = IntToStr((int)col);
		SetCharFont();
	}
}
//---------------------------------------------------------------------------
//フォント名を表示
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::FontNameItemClick(TObject *Sender)
{
	FontNamePanel->Visible = !FontNamePanel->Visible;
	SetCharFont();
}
//---------------------------------------------------------------------------
