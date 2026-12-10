//----------------------------------------------------------------------//
// NyanFi																//
//  ファイル名検索														//
//----------------------------------------------------------------------//
#include "usr_wic.h"
#include "usr_xd2tx.h"
#include "usr_highlight.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "FindDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TFindFileDlg *FindFileDlg = nullptr;

namespace {

int valid_item_index(TRadioGroup *group, int index)
{
	return (index>=0 && index<group->Items->Count)? index : 0;
}

}

//---------------------------------------------------------------------------
__fastcall TFindFileDlg::TFindFileDlg(TComponent* Owner)
	: TForm(Owner),
	  DlgInitialized(false),
	  ValidationLabel(nullptr),
	  FirstInvalidControl(nullptr),
	  FindDir(false),
	  FindBoth(false),
	  Narrow(false),
	  NoMask(false),
	  ToKeywd(false),
	  FindDate(0),
	  FindDateRel(0),
	  FindTime(0),
	  FindAttr(0),
	  FindRate(0),
	  FindFps(0),
	  FindFrWd(0),
	  FindFrHi(0),
	  FindImgWd(0),
	  FindImgHi(0),
	  FindSmpl(0),
	  FindIcon(0),
	  FindLnkCnt(0),
	  hasTime(false),
	  hasRate(false),
	  hasFrame(false),
	  hasFormat(false),
	  hasImage(false),
	  hasExif(false),
	  hasProp(false),
	  hasText(false),
	  hasIcon(false),
	  hasCode(false),
	  hasTags(false),
	  hasLCnt(false),
	  hasOther(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);

	DateMaskEdit->Text = format_Date(Date());
	FindDate    = Date();
	FindDateRel = 0;
	FindAttr    = 0;
	FindDir = FindBoth = NoMask = ToKeywd = false;

	FindTime = 0;
	FindRate = FindFps = FindFrWd = FindFrHi = FindSmpl = 0;

	Narrow	= false;
	ClearExtraCond();

	MaskComboBox->Tag	 = CBTAG_HISTORY;
	SkipDirComboBox->Tag = CBTAG_HISTORY;
	KeywordComboBox->Tag = CBTAG_HISTORY;
	TxtKwdComboBox->Tag  = CBTAG_HISTORY;
	LatLngComboBox->Tag  = CBTAG_HISTORY;

	SkipDirComboBox->Hint = LoadUsrMsg(USTR_HintMltSepSC);

	set_ComboBoxText(CodePageComboBox,
		L"\n"
		L"  932: Shift_JIS\n"
		L" 1252: ISO-8859-1 (Latin-1)\n"
		L" 1200: UTF-16\n"
		L" 1201: UTF-16(BE)\n"
		L"20127: US-ASCII\n"
		L"20932: EUC-JP\n"
		L"50220: ISO-2022-JP (JIS)\n"
		L"65000: UTF-7\n"
		L"65001: UTF-8\n");

	set_ComboBoxText(LineBrkComboBox, L"\nCR/LF\nLF\nCR\n混在\n");
	//Use the free line above OK/Cancel without changing the dialog dimensions.
	ValidationLabel = new TLabel(this);
	ValidationLabel->Parent = OkPanel;
	ValidationLabel->AutoSize = false;
	ValidationLabel->SetBounds(SCALED_THIS(12), SCALED_THIS(60),
		OkPanel->ClientWidth - SCALED_THIS(24), SCALED_THIS(18));
	ValidationLabel->Anchors = TAnchors() << akLeft << akTop << akRight;
	ValidationLabel->EllipsisPosition = epEndEllipsis;
	ValidationLabel->Caption = EmptyStr;
	ValidationLabel->ParentShowHint = false;
	ValidationLabel->ShowHint = true;
}
//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	set_ComboBox_AutoComp(this);

	DlgInitialized = false;
	//Reset once per opening; retain these values when the mask changes.
	CodePageComboBox->ItemIndex = -1;
	LineBrkComboBox->ItemIndex = -1;
	BomRadioGroup->ItemIndex = 0;
	ValidationLabel->Caption = EmptyStr;
	ValidationLabel->Hint = EmptyStr;
	FirstInvalidControl = nullptr;

	Caption = ( FindDir? L"ディレクトリ名検索" :
			   FindBoth? L"ファイル/ディレクトリ名検索" : L"ファイル名検索") + SubTitle;
	HelpContext = FindDir? 53 : 52;

	ClientHeight = 500;	//*** 高さ未定で Top 位置が変わってしまうのを防ぐ
	IniFile->LoadPosInfo(this, DialogCenter);

	IniFile->LoadComboBoxItems(MaskComboBox, FindDir? L"FindDirHistory" : L"FindHistory");
	MaskComboBox->Text = IniFile->ReadStrGen(FindDir? L"FindDirLastMask" : L"FindLastMask");

	IniFile->LoadComboBoxItems(SkipDirComboBox, L"FindSkipHistory");
	SkipDirComboBox->Text = IniFile->ReadStrGen(L"FindSkipDir");

	DateRadioGroup->ItemIndex = valid_item_index(DateRadioGroup,
		IniFile->ReadIntGen(FindDir? L"FindDirDateMode" : L"FindDateMode"));
	ResLinkCheckBox->Checked  = IniFile->ReadBoolGen(L"FindResLink");
	DirLinkCheckBox->Checked  = IniFile->ReadBoolGen(L"FindDirLink");
	DirLinkCheckBox->Visible  = FindDir || FindBoth;

	for (int i=0; i<ExtPanel->ControlCount; i++) ExtPanel->Controls[i]->Visible = false;
	ExtPanel->Visible = false;

	for (int i=0; i<BasicPanel->ControlCount; i++) {
		BasicPanel->Controls[i]->Visible = false;
		BasicPanel->Controls[i]->Align	 = alBottom;
	}

	TagsComboBox->Items->Assign(usr_TAG->TagNameList);
	TagsComboBox->Text = EmptyStr;

	//ディレクトリ
	if (FindDir) {
		MaskPanel->Visible		  = true;		MaskPanel->Align = alTop;
		KeywordPanel->Visible	  = false;
		SkipPanel->Visible		  = false;
		DatePanel->Visible		  = true;		DatePanel->Align = alTop;
		SizePanel->Visible		  = false;
		AttrPanel->Visible		  = true;		AttrPanel->Align = alTop;
		ContPanel->Visible		  = true;		ContPanel->Align = alTop;
		ContRadioGroup->ItemIndex = valid_item_index(ContRadioGroup,
			IniFile->ReadIntGen(L"FindContMode"));
		DirWarnCheckBox->Checked  = false;
		SubDirCheckBox->Visible   = false;
		ArcCheckBox->Visible	  = false;
		ExtraCheckBox->Visible	  = false;
		ExtraCheckBox->Checked	  = false;
	}
	//ファイル
	else {
		MaskPanel->Visible		  = !NoMask;	MaskPanel->Align	= alTop;
		KeywordPanel->Visible	  = true;		KeywordPanel->Align = alTop;
		SkipPanel->Visible		  = true;		SkipPanel->Align	= alTop;
		DatePanel->Visible		  = true;		DatePanel->Align	= alTop;
		SizePanel->Visible		  = true;		SizePanel->Align	= alTop;
		AttrPanel->Visible		  = true;		AttrPanel->Align	= alTop;
		ContPanel->Visible		  = false;
		CaseCheckBox->Checked	  = IniFile->ReadBoolGen(L"FindOptCase");
		AndCheckBox->Checked	  = IniFile->ReadBoolGen(L"FindOptAnd");
		RegExCheckBox->Checked	  = IniFile->ReadBoolGen(L"FindOptRegEx");
		IniFile->LoadComboBoxItems(KeywordComboBox, RegExCheckBox->Checked? L"FindPatrnHistory" : L"FindKeywdHistory");
		RelDateCheckBox->Checked  = IniFile->ReadBoolGen(L"FindOptRel");
		SizeRadioGroup->ItemIndex = valid_item_index(SizeRadioGroup,
			IniFile->ReadIntGen(L"FindSizeMode"));
		SizeEdit->Text			  = IniFile->ReadStrGen( L"FindSizeText",	L"0");

		int s_unit = IniFile->ReadIntGen(L"FindSizeUnit");
		switch (s_unit) {
		case 1:  KBRadioButton->Checked = true; break;
		case 2:  MBRadioButton->Checked = true; break;
		case 3:  GBRadioButton->Checked = true; break;
		default: BRadioButton->Checked	= true;
		}

		TimeMaskEdit->Text		  = IniFile->ReadStrGen(L"FindTimeText",	L"00:03:00");
		TimeRadioGroup->ItemIndex = valid_item_index(TimeRadioGroup,
			IniFile->ReadIntGen(L"FindTimeMode"));

		RateEdit->Text			  = IniFile->ReadStrGen(L"FindRateText",	L"128");
		RateRadioGroup->ItemIndex = valid_item_index(RateRadioGroup,
			IniFile->ReadIntGen(L"FindRateMode"));

		FpsEdit->Text			  = IniFile->ReadStrGen(L"FindFpsText",	L"30");
		FpsRadioGroup->ItemIndex  = valid_item_index(FpsRadioGroup,
			IniFile->ReadIntGen(L"FindFpsMode"));
		FrWdEdit->Text			  = IniFile->ReadStrGen(L"FindFrWdText",	L"360");
		FrWdRadioGroup->ItemIndex = valid_item_index(FrWdRadioGroup,
			IniFile->ReadIntGen(L"FindFrWdMode"));
		FrHiEdit->Text			  = IniFile->ReadStrGen(L"FindFrHiText",	L"240");
		FrHiRadioGroup->ItemIndex = valid_item_index(FrHiRadioGroup,
			IniFile->ReadIntGen(L"FindFrHiMode"));

		SmplEdit->Text			  = IniFile->ReadStrGen(L"FindSmplText",	L"44100");
		SmplRadioGroup->ItemIndex = valid_item_index(SmplRadioGroup,
			IniFile->ReadIntGen(L"FindSmplMode"));
		BitRadioGroup->ItemIndex  = valid_item_index(BitRadioGroup,
			IniFile->ReadIntGen(L"FindBitMode"));
		ChnRadioGroup->ItemIndex  = valid_item_index(ChnRadioGroup,
			IniFile->ReadIntGen(L"FindChnMode"));

		ImgWdEdit->Text 		   = IniFile->ReadStrGen(L"FindImgWdText",	L"600");
		ImgWdRadioGroup->ItemIndex = valid_item_index(ImgWdRadioGroup,
			IniFile->ReadIntGen(L"FindImgWdMode"));
		ImgHiEdit->Text 		   = IniFile->ReadStrGen(L"FindImgHiText",	L"400");
		ImgHiRadioGroup->ItemIndex = valid_item_index(ImgHiRadioGroup,
			IniFile->ReadIntGen(L"FindImgHiMode"));
		ImgMaxCheckBox->Checked	   = IniFile->ReadBoolGen(L"FindImgMax");

		GpsRangeEdit->Text		   = IniFile->ReadStrGen(L"FindGpsRange",	L"1000");
		ExifCaseCheckBox->Checked  = IniFile->ReadBoolGen(L"FindExifCase");
		ExifAndCheckBox->Checked   = IniFile->ReadBoolGen(L"FindExifAnd");
		ExifRegExCheckBox->Checked = IniFile->ReadBoolGen(L"FindExifRegEx");
		ExifKwdEdit->Text		   = EmptyStr;

		PrpCaseCheckBox->Checked  = IniFile->ReadBoolGen(L"FindPrpCase");
		PrpAndCheckBox->Checked	  = IniFile->ReadBoolGen(L"FindPrpAnd");
		PrpRegExCheckBox->Checked = IniFile->ReadBoolGen(L"FindPrpRegEx");
		PrpKwdEdit->Text		  = EmptyStr;

		TxtCaseCheckBox->Checked  = IniFile->ReadBoolGen(L"FindTxtCase");
		TxtAndCheckBox->Checked	  = IniFile->ReadBoolGen(L"FindTxtAnd");
		TxtRegExCheckBox->Checked = IniFile->ReadBoolGen(L"FindTxtRegEx");
		IniFile->LoadComboBoxItems(TxtKwdComboBox, TxtRegExCheckBox->Checked? L"FindTxtPtnHistory" : L"FindTxtKwdHistory");
		TxtKwdComboBox->Text	  = EmptyStr;

		IconEdit->Text			  = IniFile->ReadStrGen(L"FindIconText",	L"1");
		IconRadioGroup->ItemIndex = valid_item_index(IconRadioGroup,
			IniFile->ReadIntGen(L"FindIconMode"));

		LCntEdit->Text			  = IniFile->ReadStrGen(L"FindLnkCntText",	L"2");
		LCntRadioGroup->ItemIndex = valid_item_index(LCntRadioGroup,
			IniFile->ReadIntGen(L"FindLnkCntMode"));

		SubDirCheckBox->Visible   = true;
		SubDirCheckBox->Enabled   = !Narrow;
		ArcCheckBox->Visible	  = !FindBoth;
		ExtraCheckBox->Visible	  = !FindBoth && MaskPanel->Visible;

		LatLngComboBox->Items->Assign(LatLngHistory);
		LatLngComboBox->Text = EmptyStr;

		HasAdsCheckBox->Checked   = false;
		UseProcCheckBox->Checked  = false;
		NameWarnCheckBox->Checked = false;
	}

	OkPanel->Visible = true;
	SetDlgHeight();

	AttrRadioGroup->ItemIndex = valid_item_index(AttrRadioGroup,
		IniFile->ReadIntGen(FindDir? L"FindDirAttrMode" : L"FindAttrMode"));
	AttrRCheckBox->Checked	  = IniFile->ReadBoolGen(FindDir? L"FindDirAttrR" : L"FindAttrR");
	AttrHCheckBox->Checked	  = IniFile->ReadBoolGen(FindDir? L"FindDirAttrH" : L"FindAttrH");
	AttrSCheckBox->Checked	  = IniFile->ReadBoolGen(FindDir? L"FindDirAttrS" : L"FindAttrS");
	AttrACheckBox->Checked	  = IniFile->ReadBoolGen(FindDir? L"FindDirAttrA" : L"FindAttrA");
	AttrCCheckBox->Checked	  = IniFile->ReadBoolGen(FindDir? L"FindDirAttrC" : L"FindAttrC");
	AttrHCheckBox->Enabled	  = ShowHideAtr;
	AttrSCheckBox->Enabled	  = ShowSystemAtr;

	ExtraCheckBoxClick(NULL);
	ArcCheckBoxClick(NULL);

	DlgInitialized = true;

	CondChangeUpdate(NULL);

	if (MaskPanel->Visible) {
		TComboBox *focus_box = ToKeywd? KeywordComboBox : MaskComboBox;
		if (focus_box->CanFocus()) focus_box->SetFocus();
	}
	else {
		MaskComboBox->Text = EmptyStr;
		if (KeywordComboBox->CanFocus()) KeywordComboBox->SetFocus();
	}
}
//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::FormCloseQuery(TObject *Sender, bool &CanClose)
{
	if (ModalResult==mrOk) {
		FindOkActionUpdate(FindOkAction);
		if (!FindOkAction->Enabled) {
			CanClose = false;
			if (FirstInvalidControl && FirstInvalidControl->CanFocus()) FirstInvalidControl->SetFocus();
			return;
		}
		try {
			if (DateRadioGroup->ItemIndex==1 && ContainsStr(DateMaskEdit->Text, L"?")) {
				FindDateStr = DateMaskEdit->Text;
				FindDate	= 0;
			}
			else {
				if (DateRadioGroup->ItemIndex!=0) {
					FindDate    = str_to_DateTime(DateMaskEdit->Text);
					FindDateRel = RelDateCheckBox->Checked? -DaysBetween(Today(), FindDate) : 0;
				}
				FindDateStr = EmptyStr;
			}

			if (!FindDir && ExtPanel->Visible && hasTime && TimeRadioGroup->ItemIndex>0)
				FindTime = str_to_DateTime(TimeMaskEdit->Text);
			else
				FindTime = 0;
		}
		catch (EConvertError &e) {
			CanClose = false;
		}

		FindRate   = EditToInt(RateEdit);
		FindFps    = EditToInt(FpsEdit);
		FindFrWd   = EditToInt(FrWdEdit);
		FindFrHi   = EditToInt(FrHiEdit);
		FindSmpl   = EditToInt(SmplEdit);
		FindImgWd  = EditToInt(ImgWdEdit);
		FindImgHi  = EditToInt(ImgHiEdit);
		FindIcon   = EditToInt(IconEdit);
		FindLnkCnt = EditToInt(LCntEdit);
	}
}
//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	IniFile->WriteStrGen(FindDir? L"FindDirLastMask" : L"FindLastMask", MaskComboBox->Text);
	IniFile->SaveComboBoxItems(MaskComboBox, FindDir? L"FindDirHistory" : L"FindHistory");

	if (!FindDir) {
		IniFile->WriteStrGen(L"FindSkipDir", SkipDirComboBox->Text);
		IniFile->SaveComboBoxItems(SkipDirComboBox, L"FindSkipHistory");
	}

	IniFile->WriteIntGen(FindDir? L"FindDirDateMode" : L"FindDateMode",	DateRadioGroup);
	IniFile->WriteBoolGen(L"FindResLink",	ResLinkCheckBox);
	IniFile->WriteBoolGen(L"FindDirLink",	DirLinkCheckBox);

	//ディレクトリ
	if (FindDir) {
		IniFile->WriteIntGen(L"FindContMode",	ContRadioGroup);
	}
	//ファイル
	else {
		IniFile->SaveComboBoxItems(KeywordComboBox, RegExCheckBox->Checked?    L"FindPatrnHistory"  : L"FindKeywdHistory");
		IniFile->SaveComboBoxItems(TxtKwdComboBox,  TxtRegExCheckBox->Checked? L"FindTxtPtnHistory" : L"FindTxtKwdHistory");

		IniFile->WriteBoolGen(L"FindOptCase",	CaseCheckBox);
		IniFile->WriteBoolGen(L"FindOptAnd",		AndCheckBox);
		IniFile->WriteBoolGen(L"FindOptRegEx",	RegExCheckBox);
		IniFile->WriteBoolGen(L"FindOptRel", 	RelDateCheckBox);
		IniFile->WriteIntGen(L"FindSizeMode",	SizeRadioGroup);
		IniFile->WriteStrGen(L"FindSizeText",	SizeEdit);

		int s_unit = 0;
		if		(KBRadioButton->Checked) s_unit = 1;
		else if (MBRadioButton->Checked) s_unit = 2;
		else if (GBRadioButton->Checked) s_unit = 3;
		IniFile->WriteIntGen(L"FindSizeUnit",	s_unit);

		IniFile->WriteStrGen(L"FindTimeText",	TimeMaskEdit->Text);
		IniFile->WriteIntGen(L"FindTimeMode",	TimeRadioGroup);

		IniFile->WriteStrGen(L"FindRateText",	RateEdit);
		IniFile->WriteIntGen(L"FindRateMode",	RateRadioGroup);

		IniFile->WriteStrGen(L"FindFpsText",	FpsEdit);
		IniFile->WriteIntGen(L"FindFpsMode",	FpsRadioGroup);
		IniFile->WriteStrGen(L"FindFrWdText",	FrWdEdit);
		IniFile->WriteIntGen(L"FindFrWdMode",	FrWdRadioGroup);
		IniFile->WriteStrGen(L"FindFrHiText",	FrHiEdit);
		IniFile->WriteIntGen(L"FindFrHiMode",	FrHiRadioGroup);

		IniFile->WriteStrGen(L"FindSmplText",	SmplEdit);
		IniFile->WriteIntGen(L"FindSmplMode",	SmplRadioGroup);
		IniFile->WriteIntGen(L"FindBitMode",	BitRadioGroup);
		IniFile->WriteIntGen(L"FindChnMode",	ChnRadioGroup);

		IniFile->WriteStrGen(L"FindImgWdText",	ImgWdEdit);
		IniFile->WriteIntGen(L"FindImgWdMode",	ImgWdRadioGroup);
		IniFile->WriteStrGen(L"FindImgHiText",	ImgHiEdit);
		IniFile->WriteIntGen(L"FindImgHiMode",	ImgHiRadioGroup);
		IniFile->WriteBoolGen(L"FindImgMax",	ImgMaxCheckBox);

		IniFile->WriteStrGen(L"FindGpsRange",	GpsRangeEdit);
		IniFile->WriteBoolGen(L"FindExifCase",	ExifCaseCheckBox);
		IniFile->WriteBoolGen(L"FindExifAnd",	ExifAndCheckBox);
		IniFile->WriteBoolGen(L"FindExifRegEx",	ExifRegExCheckBox);

		IniFile->WriteBoolGen(L"FindPrpCase",	PrpCaseCheckBox);
		IniFile->WriteBoolGen(L"FindPrpAnd",	PrpAndCheckBox);
		IniFile->WriteBoolGen(L"FindPrpRegEx",	PrpRegExCheckBox);

		IniFile->WriteBoolGen(L"FindTxtCase",	TxtCaseCheckBox);
		IniFile->WriteBoolGen(L"FindTxtAnd",	TxtAndCheckBox);
		IniFile->WriteBoolGen(L"FindTxtRegEx",	TxtRegExCheckBox);

		IniFile->WriteStrGen(L"FindIconText",	IconEdit);
		IniFile->WriteIntGen(L"FindIconMode",	IconRadioGroup);

		IniFile->WriteStrGen(L"FindLnkCntText",	LCntEdit);
		IniFile->WriteIntGen(L"FindLnkCntMode",	LCntRadioGroup);

		IniFile->WriteBoolGen(L"FindSubDir",	SubDirCheckBox);
		IniFile->WriteBoolGen(L"FindArchive",	ArcCheckBox);

		if (ExtraCheckBox->Visible) IniFile->WriteBoolGen(L"FindExtra", ExtraCheckBox);

		LatLngHistory->Assign(LatLngComboBox->Items);
	}

	IniFile->WriteIntGen( FindDir? L"FindDirAttrMode" : L"FindAttrMode",	AttrRadioGroup);
	IniFile->WriteBoolGen(FindDir? L"FindDirAttrR" : L"FindAttrR",		AttrRCheckBox);
	IniFile->WriteBoolGen(FindDir? L"FindDirAttrH" : L"FindAttrH",		AttrHCheckBox);
	IniFile->WriteBoolGen(FindDir? L"FindDirAttrS" : L"FindAttrS",		AttrSCheckBox);
	IniFile->WriteBoolGen(FindDir? L"FindDirAttrA" : L"FindAttrA",		AttrACheckBox);
	IniFile->WriteBoolGen(FindDir? L"FindDirAttrC" : L"FindAttrC",		AttrCCheckBox);

	FindDir  = false;
	SubTitle = EmptyStr;
}

//---------------------------------------------------------------------------
//ダイアログの高さを設定
//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::SetDlgHeight()
{	
	int h1 = 0;
	for (int i=0; i<BasicPanel->ControlCount; i++) {
		if (BasicPanel->Controls[i]->Visible) h1 += BasicPanel->Controls[i]->Height;
	}
	int h2 = 0;
	if (ExtPanel->Visible) {
		for (int i=0; i<ExtPanel->ControlCount; i++) {
			if (ExtPanel->Controls[i]->Visible) h2 += ExtPanel->Controls[i]->Height;
		}
	}
	ClientHeight = std::max(h1, h2);
}

//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
//拡張検索をクリア
//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::ClearExtraCond()
{
	hasTime = hasRate = hasFrame = hasFormat = hasImage = hasExif = hasProp = hasText = hasIcon = hasCode = false;
	hasTags	= hasLCnt = hasOther = false;
}

//---------------------------------------------------------------------------
//検索履歴の入れ換え
//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::RegExCheckBoxClick(TObject *Sender)
{
	if (DlgInitialized)
		change_ComboBoxHistory(KeywordComboBox, L"FindKeywdHistory", L"FindPatrnHistory", RegExCheckBox->Checked);
}
//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::TxtRegExCheckBoxClick(TObject *Sender)
{
	if (DlgInitialized)
		change_ComboBoxHistory(TxtKwdComboBox, L"FindTxtKwdHistory", L"FindTxtPtnHistory", TxtRegExCheckBox->Checked);
}

//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::ExtraCheckBoxClick(TObject *Sender)
{
	if (ExtraCheckBox->Visible && ExtraCheckBox->Checked) {
		ExtPanel->Visible = true;
		ClientWidth = BasicPanel->Width + ExtPanel->Width + SCALED_THIS(8);
		MaskComboBoxChange(NULL);
	}
	else {
		ExtPanel->Visible = false;
		ClientWidth = BasicPanel->Width;
		SetDlgHeight();
		ClearExtraCond();
	}
}
//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::ArcCheckBoxClick(TObject *Sender)
{
	if (ArcCheckBox->Checked && ExtraCheckBox->Visible) {
		ExtraCheckBox->Checked = false;
		ExtraCheckBoxClick(NULL);
	}
	ExtraCheckBox->Enabled = !ArcCheckBox->Checked;
}

//---------------------------------------------------------------------------
//マスクの変更
//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::MaskComboBoxChange(TObject *Sender)
{
	if (!ExtPanel->Visible) {
		ClearExtraCond();
		return;
	}

	UnicodeString fext = get_extension(MaskComboBox->Text);
	bool is_text = test_TxtFile(MaskComboBox->Text);
	hasTime   = test_FileExt(fext, FEXT_DURATION);
	hasRate   = test_FileExt(fext, L".mp3.wma");
	hasFrame  = test_FileExt(fext, FEXT_VIDEO);
	hasFormat = test_FileExt(fext, L".wav.flac");
	hasImage  = test_FileExt(fext, FEXT_IMAGE + get_img_fext() + FEXT_PSP);
	hasExif   = test_ExifExt(fext);
	hasText   = is_text || xd2tx_TestExt(fext);
	hasCode   = is_text;
	hasProp   = test_FileExt(fext,
					FEXT_APPINFO FEXT_VIDEO FEXT_HTML FEXT_FONT FEXT_XD2T_PRP FEXT_PSP
					L".mp3.flac.opus.png.gif.webp.ico.cur.ani.lnk.pdf");
	hasIcon   = test_FileExt(fext, FEXT_ICON_CNT);
	hasTags	  = (usr_TAG->TagNameList->Count>0);
	hasLCnt   = hasOther = true;

	bool vTime   = TimePanel->Visible;
	bool vRate   = RatePanel->Visible;
	bool vFrame  = FpsPanel->Visible;
	bool vFormat = FrmtPanel->Visible;
	bool vImage  = ImgSzPanel->Visible;
	bool vExif   = ExifPanel->Visible;
	bool vText   = TextPanel->Visible;
	bool vCode   = CodePanel->Visible;
	bool vProp   = PropPanel->Visible;
	bool vIcon   = IconPanel->Visible;
	bool vLCnt	 = LCntPanel->Visible;
	bool vOther	 = OtherPanel->Visible;
	bool vTag	 = TagsPanel->Visible;

	if (vTime  != hasTime  || vRate != hasRate || vFrame != hasFrame || vFormat != hasFormat ||
		vImage != hasImage || vExif != hasExif || vText  != hasText  || vCode   != hasCode ||
		vProp  != hasProp  || vIcon != hasIcon || vTag   != hasTags  ||
		vLCnt  != hasLCnt || vOther != hasOther)
	{
		for (int i=0; i<ExtPanel->ControlCount; i++) {
			ExtPanel->Controls[i]->Visible = false;
			ExtPanel->Controls[i]->Align   = alBottom;
		}

		TimePanel->Visible	 = hasTime;		TimePanel->Align  = alTop;
		FpsPanel->Visible	 = hasFrame;	FpsPanel->Align   = alTop;
		FrSzPanel->Visible	 = hasFrame;	FrSzPanel->Align  = alTop;
		RatePanel->Visible	 = hasRate;		RatePanel->Align  = alTop;
		FrmtPanel->Visible	 = hasFormat;	FrmtPanel->Align  = alTop;
		ImgSzPanel->Visible  = hasImage; 	ImgSzPanel->Align = alTop;
		ExifPanel->Visible	 = hasExif;		ExifPanel->Align  = alTop;
		PropPanel->Visible	 = hasProp;		PropPanel->Align  = alTop;
		TextPanel->Visible	 = hasText;		TextPanel->Align  = alTop;
		CodePanel->Visible	 = hasCode;		CodePanel->Align  = alTop;
		IconPanel->Visible	 = hasIcon;		IconPanel->Align  = alTop;

		//スペーサ
		for (int i=0; i<ExtPanel->ControlCount; i++) {
			if (ExtPanel->Controls[i]->Visible) {
				PanelSpacer->Visible = true;	PanelSpacer->Align = alTop;	break;
			}
		}

		TagsPanel->Visible  = hasTags;		TagsPanel->Align  = alTop;
		LCntPanel->Visible  = hasLCnt;		LCntPanel->Align  = alTop;
		OtherPanel->Visible = hasOther;		OtherPanel->Align = alTop;
		SetDlgHeight();
		//Hidden conditions retain their inputs; hasCode gates their use in searches.
	}

	//パネル構成が同じ拡張子間でも見出しは更新する
	PropGroupBox->Caption =
		test_AppInfExt(fext)?	L"アプリケーション情報(&I)" :
		test_HtmlExt(fext)?		L"ヘッダ情報(&I)" :
		hasExif?				L"Exif情報(&I)" :
		test_Mp3Ext(fext)?		L"ID3タグ情報(&I)" :
		(test_FlacExt(fext) || SameText(fext, L".opus"))?
								L"コメント情報(&I)" :
		test_LnkExt(fext)?		L"ショートカット情報(&I)" :
		test_IcoExt(fext)?		L"アイコン情報(&I)" :
		(test_CurExt(fext) || test_AniExt(fext))?
								L"カーソル情報(&I)" : L"ファイル情報(&I)";
	IconGroupBox->Caption = test_CurExt(fext)? L"画像数(&N)" : L"アイコン数(&N)";
	ExtPanel->Caption = EmptyStr;
	CondChangeUpdate(NULL);
}

//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::DateMaskEditChange(TObject *Sender)
{
	if (!ContainsStr(DateMaskEdit->Text, L"?")) {
		try {
			TDateTime dt = str_to_DateTime(DateMaskEdit->Text);
			int r_day = RelDateCheckBox->Checked? DaysBetween(Today(), dt) : 0;
			DateMaskEdit->Hint = (r_day==0)? UnicodeString(L"本日") : UnicodeString().sprintf(L"%d日前", r_day);
		}
		catch (EConvertError &e) {
			DateMaskEdit->Hint = EmptyStr;
		}
	}
	else {
		DateMaskEdit->Hint = EmptyStr;
	}
}
//---------------------------------------------------------------------------
//ボタンによる日付の変更
//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::DateBtnClick(TObject *Sender)
{
	TButton *bp = (TButton*)Sender;

	if (SameStr(bp->Caption, L"本日")) {
		FindDate = Date();
	}
	else {
		try {
			FindDate = str_to_DateTime(DateMaskEdit->Text);
			switch (idx_of_word_i(L"-1D|-7D|-1M|-1Y", bp->Caption)) {
			case 0: FindDate -= 1;						break;
			case 1: FindDate -= 7;						break;
			case 2: FindDate = IncMonth(FindDate, -1);	break;
			case 3: FindDate = IncYear(FindDate, -1);	break;
			}
		}
		catch (EConvertError &e) {
			msgbox_ERR(USTR_IllegalDate);
			if (DateMaskEdit->CanFocus()) DateMaskEdit->SetFocus();
			FindDate = Date();
		}
	}

	DateMaskEdit->Text = format_Date(FindDate);
}

//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::AttrCheckBoxClick(TObject *Sender)
{
	if (!AttrRCheckBox->Checked && !AttrACheckBox->Checked
		&& (!ShowHideAtr || (!AttrHCheckBox->Checked && ShowHideAtr))
		&& (!ShowSystemAtr || (!AttrSCheckBox->Checked && ShowSystemAtr))
		&& !AttrCCheckBox->Checked)
			AttrRadioGroup->ItemIndex = 0;
}

//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::CondChangeUpdate(TObject *Sender)
{
	CodePanel->Color = get_PanelColor(CodePageComboBox->Text.IsEmpty() && LineBrkComboBox->Text.IsEmpty());
	DatePanel->Color = get_PanelColor(DateRadioGroup->ItemIndex==0);
	SizePanel->Color = get_PanelColor(SizeRadioGroup->ItemIndex==0);
	ContPanel->Color = get_PanelColor(ContRadioGroup->ItemIndex==0 && !DirWarnCheckBox->Checked);
	AttrPanel->Color = get_PanelColor(AttrRadioGroup->ItemIndex==0);
	TimePanel->Color = get_PanelColor(TimeRadioGroup->ItemIndex==0);
	RatePanel->Color = get_PanelColor(RateRadioGroup->ItemIndex==0);
	FpsPanel->Color  = get_PanelColor(FpsRadioGroup->ItemIndex==0);
	FrSzPanel->Color = get_PanelColor(FrWdRadioGroup->ItemIndex==0  && FrHiRadioGroup->ItemIndex==0);
	ImgSzPanel->Color= get_PanelColor(ImgWdRadioGroup->ItemIndex==0 && ImgHiRadioGroup->ItemIndex==0);
	IconPanel->Color = get_PanelColor(IconRadioGroup->ItemIndex==0);
	TagsPanel->Color = get_PanelColor(TagsComboBox->Text.IsEmpty());
	LCntPanel->Color = get_PanelColor(LCntRadioGroup->ItemIndex==0);
	OtherPanel->Color=
		get_PanelColor(!NameWarnCheckBox->Checked && !HasAdsCheckBox->Checked && !UseProcCheckBox->Checked);
	FrmtPanel->Color =
		get_PanelColor(SmplRadioGroup->ItemIndex==0 && BitRadioGroup->ItemIndex==0 && ChnRadioGroup->ItemIndex==0);
	ExifPanel->Color =
		get_PanelColor(ExifKwdEdit->Text.IsEmpty() && (LatLngComboBox->Text.IsEmpty() || GpsRangeEdit->Text.IsEmpty()));

	PropPanel->Color = get_PanelColor(PrpKwdEdit->Text.IsEmpty());
	TextPanel->Color = get_PanelColor(TxtKwdComboBox->Text.IsEmpty());

	double range = EditToInt(GpsRangeEdit, 0)/1000.0;
	KmLabel->Caption = (range>=1.0)? UnicodeString().sprintf(L"%.1f km", range) : EmptyStr;

	DateMaskEdit->EditMask = (DateRadioGroup->ItemIndex==1)? L"!cccc/cc/cc;1;_" : L"!9999/99/99;1;_";

	UnicodeString tmp = CodePageComboBox->Text;
	int cpag = tmp.IsEmpty()? -1 : get_tkn(tmp, L':').ToIntDef(0);
	BomRadioGroup->Enabled = (cpag==1200 || cpag==1201 || cpag==65001);
	if (!BomRadioGroup->Enabled) BomRadioGroup->ItemIndex = 0;

	UnicodeString tit = get_tkn(PropGroupBox->Caption, L"I)") + L"I)";
	if (UseProcCheckBox->Checked) tit += L" /プロセス情報";
	PropGroupBox->Caption = tit;
}

//---------------------------------------------------------------------------
//OK
//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::FindOkActionExecute(TObject *Sender)
{
	add_ComboBox_history(MaskComboBox);

	if (!FindDir) {
		add_ComboBox_history(KeywordComboBox);
		IniFile->SaveComboBoxItems(KeywordComboBox, RegExCheckBox->Checked? L"FindPatrnHistory" : L"FindKeywdHistory");
		add_ComboBox_history(SkipDirComboBox);
		IniFile->SaveComboBoxItems(SkipDirComboBox, L"FindSkipHistory");
	}

	if (hasText) {
		add_ComboBox_history(TxtKwdComboBox);
		IniFile->SaveComboBoxItems(TxtKwdComboBox, TxtRegExCheckBox->Checked? L"FindTxtPtnHistory" : L"FindTxtKwdHistory");
	}

	if (hasExif) add_ComboBox_history(LatLngComboBox);

	FindAttr = 0;
	if (AttrRCheckBox->Checked)					 FindAttr |= faReadOnly;
	if (AttrACheckBox->Checked)					 FindAttr |= faArchive;
	if (AttrHCheckBox->Checked && ShowHideAtr)	 FindAttr |= faHidden;
	if (AttrSCheckBox->Checked && ShowSystemAtr) FindAttr |= faSysFile;
	if (AttrCCheckBox->Checked)					 FindAttr |= faCompressed;
}
//---------------------------------------------------------------------------
bool __fastcall TFindFileDlg::IsInvalidRegEx(
	RegExValidationCache &cache, bool active, const UnicodeString &pattern)
{
	if (!cache.Initialized || cache.Active!=active || !SameStr(cache.Pattern, pattern)) {
		cache.Initialized = true;
		cache.Active = active;
		cache.Pattern = pattern;
		cache.Invalid = active && !chk_RegExPtn(pattern);
	}
	return cache.Invalid;
}

//---------------------------------------------------------------------------
void __fastcall TFindFileDlg::FindOkActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	if (!DlgInitialized || !ValidationLabel) {
		ap->Enabled = false;
		return;
	}

	//正規表現パターンのチェック
	bool k_reg_ng = IsInvalidRegEx(KeywordRegExCache,
		!FindDir && RegExCheckBox->Checked && !KeywordComboBox->Text.IsEmpty(), KeywordComboBox->Text);
	ErrMarkList->SetErrFrame(this, KeywordComboBox, k_reg_ng);

	bool p_reg_ng = IsInvalidRegEx(PropRegExCache,
		!FindDir && ExtPanel->Visible && hasProp && PrpRegExCheckBox->Checked &&
		!PrpKwdEdit->Text.IsEmpty(), PrpKwdEdit->Text);
	ErrMarkList->SetErrFrame(this, PrpKwdEdit, p_reg_ng);

	bool t_reg_ng = IsInvalidRegEx(TextRegExCache,
		!FindDir && ExtPanel->Visible && hasText && TxtRegExCheckBox->Checked &&
		!TxtKwdComboBox->Text.IsEmpty(), TxtKwdComboBox->Text);
	ErrMarkList->SetErrFrame(this, TxtKwdComboBox, t_reg_ng);

	bool e_reg_ng = IsInvalidRegEx(ExifRegExCache,
		!FindDir && ExtPanel->Visible && hasExif && ExifRegExCheckBox->Checked &&
		!ExifKwdEdit->Text.IsEmpty(), ExifKwdEdit->Text);
	ErrMarkList->SetErrFrame(this, ExifKwdEdit, e_reg_ng);

	//日付のチェック
	UnicodeString dtstr = DateMaskEdit->Text;
	bool date_ng = false;
	bool use_wc  = (DateRadioGroup->ItemIndex==1 && ContainsStr(dtstr, L"?"));
	RelDateCheckBox->Enabled = !use_wc;
	try {
		if (DateRadioGroup->ItemIndex>0) {
			if (ContainsStr(dtstr, L" ")) Abort();
			if (use_wc) {
				for (int i=1; i<=dtstr.Length(); i++) {
					if (!iswdigit(dtstr[i]) && dtstr[i]!=L'/' && dtstr[i]!=L'?') Abort();
				}
			}
			else {
				if (ContainsStr(dtstr, L"?")) Abort();
				FindDate = str_to_DateTime(dtstr);
			}
		}
	}
	catch (EAbort &e) {
		date_ng = true;
	}
	catch (EConvertError &e) {
		date_ng = true;
	}
	ErrMarkList->SetErrFrame(this, DateMaskEdit, date_ng);

	DateBtn2->Enabled = !use_wc;
	DateBtn3->Enabled = !use_wc;
	DateBtn4->Enabled = !use_wc;
	DateBtn5->Enabled = !use_wc;

	//タイムのチェック
	bool time_ng = false;
	if (!FindDir && ExtPanel->Visible && hasTime && TimeRadioGroup->ItemIndex>0) {
		try {
			FindTime = str_to_DateTime(TimeMaskEdit->Text);
		}
		catch (EConvertError &e) {
			time_ng = true;
		}
	}
	ErrMarkList->SetErrFrame(this, TimeMaskEdit, time_ng);

	ap->Enabled = (!k_reg_ng && !p_reg_ng && !t_reg_ng && !e_reg_ng && !date_ng && !time_ng);

	UnicodeString first_error, errors;
	FirstInvalidControl = nullptr;
	auto add_error = [&](bool invalid, TWinControl *control, const UnicodeString &message) {
		if (!invalid) return;
		if (first_error.IsEmpty()) {
			first_error = message;
			FirstInvalidControl = control;
		}
		if (!errors.IsEmpty()) errors += L"\n";
		errors += message;
	};
	add_error(k_reg_ng, KeywordComboBox, L"検索語の正規表現が正しくありません。");
	add_error(p_reg_ng, PrpKwdEdit, L"ファイル情報の検索語の正規表現が正しくありません。");
	add_error(t_reg_ng, TxtKwdComboBox, L"本文検索語の正規表現が正しくありません。");
	add_error(e_reg_ng, ExifKwdEdit, L"Exif検索語の正規表現が正しくありません。");
	add_error(date_ng, DateMaskEdit, L"更新日付の入力を確認してください。");
	add_error(time_ng, TimeMaskEdit, L"再生時間の入力を確認してください。");
	if (!SameStr(ValidationLabel->Caption, first_error)) ValidationLabel->Caption = first_error;
	if (!SameStr(ValidationLabel->Hint, errors)) ValidationLabel->Hint = errors;
	ValidationLabel->Font->Color = col_Error;

	ImgWdEdit->EditLabel->Caption = ImgMaxCheckBox->Checked? L"長" : L"幅";
	ImgHiEdit->EditLabel->Caption = ImgMaxCheckBox->Checked? L"短" : L"高";

	AndCheckBox->Enabled	 = !RegExCheckBox->Checked;
	ExifAndCheckBox->Enabled = !ExifRegExCheckBox->Checked;
	PrpAndCheckBox->Enabled  = !PrpRegExCheckBox->Checked;
	TxtAndCheckBox->Enabled  = !TxtRegExCheckBox->Checked;

	KeywordComboBox->Tag
		= CBTAG_HISTORY | (KeywordComboBox->Focused()? CBTAG_RGEX_V : 0) | (RegExCheckBox->Checked? CBTAG_RGEX_E : 0);
	TxtKwdComboBox->Tag
		= CBTAG_HISTORY | (TxtKwdComboBox->Focused()? CBTAG_RGEX_V : 0) | (TxtRegExCheckBox->Checked? CBTAG_RGEX_E : 0);
	ExifKwdEdit->Tag
		= (ExifKwdEdit->Focused()? EDTAG_RGEX_V : 0) | (ExifRegExCheckBox->Checked? EDTAG_RGEX_E : 0);
	PrpKwdEdit->Tag
		= (PrpKwdEdit->Focused()? EDTAG_RGEX_V : 0) | (PrpRegExCheckBox->Checked? EDTAG_RGEX_E : 0);
}
//---------------------------------------------------------------------------

