//----------------------------------------------------------------------//
// NyanFi																//
//  文字列検索(テキストビューア)										//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "TxtViewer.h"
#include "MainFrm.h"
#include "GenInfDlg.h"
#include "ExTViewer.h"
#include "FindTxtDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TFindTextDlg *FindTextDlg;

//---------------------------------------------------------------------------
__fastcall TFindTextDlg::TFindTextDlg(TComponent* Owner)
	: TForm(Owner), Viewer(nullptr), DlgInitialized(false), KeyHandled(false),
	  fromTV(false), ExTViewer(nullptr)
{
}
//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);

	FindComboBox->Tag = CBTAG_HISTORY;

	set_ComboBoxText(CodePageComboBox,
		L"Shift_JIS\n"
		L"ISO-8859-1\n"
		L"UTF-16\n"
		L"UTF-16BE\n"
		L"US-ASCII\n"
		L"EUC-JP\n"
		L"UTF-7\n"
		L"UTF-8\n");

}

//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	set_ComboBox_AutoComp(this);

	DlgInitialized = false;
	KeyHandled = false;

	Viewer = ExTViewer? ExTViewer->ExViewer : fromTV? TxtViewer : nullptr;

	IniFile->LoadPosInfo(this, DialogCenter, (ExTViewer? L"ExFindText": L""));

	CaseCheckBox->Checked  = IniFile->ReadBoolGen(L"FindTxtDlgCase");
	WordCheckBox->Checked  = IniFile->ReadBoolGen(L"FindTxtDlgWord");
	RegExCheckBox->Checked = IniFile->ReadBoolGen(L"FindTxtDlgRegEx");
	set_MigemoCheckBox(MigemoCheckBox, L"FindTxtDlgMigemo");

	IniFile->LoadComboBoxItems(FindComboBox, RegExCheckBox->Checked? L"FindPtnHistory" : L"FindTxtHistory");

	if (Viewer) {
		FindComboBox->Text = Viewer->get_SelText();
		if (FindComboBox->Text.IsEmpty()) FindComboBox->Text = Viewer->FindWord;
	}
	else {
		FindComboBox->Text = GeneralInfoDlg->FindWord;
	}

	int up_down = IniFile->ReadIntGen(L"FindTxtDlgUpDown", 1);
	if (up_down!=0 && up_down!=1) up_down = 1;
	((up_down==1)? DownRadioBtn : UpRadioBtn)->Checked = true;

	BytesCheckBox->Checked		= IniFile->ReadBoolGen(L"FindTxtDlgBytes");
	HighlightCheckBox->Checked	= IniFile->ReadBoolGen(L"FindTxtDlgHighlight");
	CloseCheckBox->Checked		= IniFile->ReadBoolGen(L"FindTxtDlgClose");
	int idx = IniFile->ReadIntGen(L"FindTxtDlgCodePage");
	CodePageComboBox->ItemIndex = (idx>=0 && idx<CodePageComboBox->Items->Count)? idx : 0;

	HighlightCheckBox->Visible  = (Viewer!=nullptr);

	DlgInitialized = true;
	FindOptChangedClick(NULL);
	if (Viewer) Viewer->Repaint(true);
}
//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	DlgInitialized = false;
	if (Viewer) Viewer->Highlight = HighlightCheckBox->Checked;

	IniFile->SavePosInfo(this, (ExTViewer? L"ExFindText" : null_TCHAR));

	IniFile->SaveComboBoxItems(FindComboBox, RegExCheckBox->Checked? _T("FindPtnHistory") : _T("FindTxtHistory"));

	IniFile->WriteIntGen(L"FindTxtDlgUpDown",		DownRadioBtn->Checked? 1 : 0);
	IniFile->WriteBoolGen(L"FindTxtDlgCase",		CaseCheckBox);
	IniFile->WriteBoolGen(L"FindTxtDlgWord",		WordCheckBox);
	IniFile->WriteBoolGen(L"FindTxtDlgRegEx",		RegExCheckBox);
	IniFile->WriteBoolGen(L"FindTxtDlgMigemo",		MigemoCheckBox);
	IniFile->WriteBoolGen(L"FindTxtDlgBytes",		BytesCheckBox);
	IniFile->WriteBoolGen(L"FindTxtDlgHighlight",	HighlightCheckBox);
	IniFile->WriteBoolGen(L"FindTxtDlgClose",		CloseCheckBox);
	IniFile->WriteIntGen(L"FindTxtDlgCodePage",		CodePageComboBox);

	fromTV	   = false;
	ExTViewer  = nullptr;
	Viewer     = nullptr;
	KeyHandled = false;
	RegExPtn   = EmptyStr;
}

//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}

//---------------------------------------------------------------------------
//オプションの変更
//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::FindOptChangedClick(TObject *Sender)
{
	if (!DlgInitialized) return;

	BinPanel->Visible = Viewer && Viewer->isBinary;
	bool not_bytes = !BinPanel->Visible || !BytesCheckBox->Checked;
	WordCheckBox->Enabled   = not_bytes;
	MigemoCheckBox->Enabled = not_bytes;
	RegExCheckBox->Enabled  = not_bytes;

	set_FormTitle(this, not_bytes? L"文字列検索" : L"バイト列検索");
	HighlightCheckBox->Enabled = not_bytes;
	if (Viewer) Viewer->Highlight = not_bytes && HighlightCheckBox->Checked;
	CodePageComboBox->Enabled  = !not_bytes;
	SetFindFocus();
	FindComboBoxChange(FindComboBox);
}
//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::MigemoCheckBoxClick(TObject *Sender)
{
	if (MigemoCheckBox->Enabled && MigemoCheckBox->Checked) {
		RegExCheckBox->Checked = false;
		RegExCheckBox->Enabled = false;
	}
	else {
		RegExCheckBox->Enabled = !BinPanel->Visible || !BytesCheckBox->Checked;
	}

	FindComboBox->SetFocus();
	FindComboBoxChange(FindComboBox);
}
//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::RegExCheckBoxClick(TObject *Sender)
{
	if (DlgInitialized) {
		change_ComboBoxHistory(FindComboBox, L"FindTxtHistory", L"FindPtnHistory", RegExCheckBox->Checked);
		FindComboBox->SetFocus();
		FindComboBoxChange(FindComboBox);
	}
}
//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::SubOptClick(TObject *Sender)
{
	SetFindFocus();
}

//---------------------------------------------------------------------------
//検索文字列が変化したらビューアの表示を更新
//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::FindComboBoxChange(TObject *Sender)
{
	bool regex_ng = false;

	if (Viewer) {
		Viewer->isCase		= CaseCheckBox->Checked;
		Viewer->isWord		= WordCheckBox->Checked;
		Viewer->isRegEx 	= RegExCheckBox->Checked;
		Viewer->isMigemo	= MigemoCheckBox->Enabled && MigemoCheckBox->Checked;
		Viewer->isBytes 	= BinPanel->Visible && BytesCheckBox->Checked;
		Viewer->FindWord	= FindComboBox->Text;
		if (Viewer->isBytes)
			Viewer->BinCodePage = get_CodePageOfName(CodePageComboBox->Text);

		UnicodeString ptn;
		if (!Viewer->FindWord.IsEmpty()) {
			//バイト列
			if (Viewer->isBytes) {
				ptn = Viewer->FindWord;
				if (is_quot(ptn)) {
					if (exclude_quot(ptn).IsEmpty()) ptn = EmptyStr;
				}
				else {
					//数値チェック
					TStringDynArray b_lst = SplitString(Trim(ptn), L" ");
					try {
						for (int i=0; i<b_lst.Length; i++) {
							UnicodeString s = b_lst[i];
							if (s.Length()==2) {
								UnicodeString hex = L"0x" + ReplaceStr(s, L"?", L"0");
								hex.ToInt();
							}
							else if (s.Length()==8) {
								for (int j=1; j<=s.Length(); j++) {
									if (s[j]!=L'0' && s[j]!=L'1' && s[j]!=L'?') Abort();
								}
							}
							else Abort();
						}
					}
					catch (...) {
						ptn = EmptyStr;
					}
				}
			}
			//文字列
			else {
				if (Viewer->isRegEx && !Viewer->isMigemo)
					ptn = Viewer->FindWord;
				else
					ptn = usr_Migemo->GetRegExPtn(Viewer->isMigemo, Viewer->FindWord, 1);

				//正規表現パターンのチェック
				if (!chk_RegExPtn(ptn)) {
					regex_ng = true;
					ptn = EmptyStr;
				}
			}
		}
		Viewer->RegExPtn = RegExPtn = ptn;
		Viewer->Repaint(true);
	}
	else {
		GeneralInfoDlg->FindWord = FindComboBox->Text;
		UnicodeString ptn;
		if (!FindComboBox->Text.IsEmpty()) {
			if (RegExCheckBox->Checked)
				ptn = FindComboBox->Text;
			else
				ptn = usr_Migemo->GetRegExPtn(MigemoCheckBox->Enabled && MigemoCheckBox->Checked, FindComboBox->Text, 1);
			//正規表現パターンのチェック
			if (!chk_RegExPtn(ptn)) {
				regex_ng = true;
				ptn = EmptyStr;
			}
		}
		GeneralInfoDlg->RegExPtn = RegExPtn = ptn;
	}

	ErrMarkList->SetErrFrame(this, FindComboBox, regex_ng);
}
//---------------------------------------------------------------------------
//検索文字列欄でのキー操作
//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::FindComboBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	KeyHandled = false;
	switch (idx_of_word_i(L"Ctrl+N|Ctrl+D|Ctrl+P|Ctrl+U|Ctrl+M|Ctrl+R|Ctrl+W|Ctrl+B", get_KeyStr(Key, Shift))) {
	case 0: case 1:
		DownRadioBtn->Checked = true;
		Repaint();
		FindNextAction->Execute();
		break;
	case 2: case 3:
		UpRadioBtn->Checked = true;
		Repaint();
		FindNextAction->Execute();
		break;
	case 4:
		if (MigemoCheckBox->Enabled) MigemoCheckBox->Checked = !MigemoCheckBox->Checked;
		break;
	case 5:
		if (RegExCheckBox->Enabled) RegExCheckBox->Checked = !RegExCheckBox->Checked;
		break;
	case 6:
		if (WordCheckBox->Enabled) WordCheckBox->Checked = !WordCheckBox->Checked;
		break;
	case 7:
		if (BinPanel->Visible) BytesCheckBox->Checked = !BytesCheckBox->Checked;
		break;
	default:
		return;
	}

	KeyHandled = true;
	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::FindComboBoxKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (KeyHandled) {
		KeyHandled = false;
		Key = 0;
	}
}

//---------------------------------------------------------------------------
//検索
//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::FindNextActionExecute(TObject *Sender)
{
	bool to_save =false;

	if (Viewer) {
		if (fromTV && !NyanFiForm->TxtScrollPanel->Visible) return;

		Viewer->ExeCommand(DownRadioBtn->Checked? L"FindDown" : L"FindUp");
		if (Viewer->LastFound && !Viewer->isMigemo) {
			add_ComboBox_history(FindComboBox, Viewer->FindWord);
			to_save = true;
		}
	}
	else {
		if (GeneralInfoDlg->FindText(DownRadioBtn->Checked)) {
			if (!MigemoCheckBox->Enabled || !MigemoCheckBox->Checked) {
				add_ComboBox_history(FindComboBox);
				to_save = true;
			}
		}
	}

	if (to_save) IniFile->SaveComboBoxItems(FindComboBox, RegExCheckBox->Checked? L"FindPtnHistory" : L"FindTxtHistory");

	if (CloseCheckBox->Checked)
		Close();
	else
		SetFindFocus();
}
//---------------------------------------------------------------------------
void __fastcall TFindTextDlg::FindNextActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !RegExPtn.IsEmpty();

	FindComboBox->Tag
		= CBTAG_HISTORY | (FindComboBox->Focused()? CBTAG_RGEX_V : 0) | (RegExCheckBox->Checked? CBTAG_RGEX_E : 0);
}
//---------------------------------------------------------------------------
