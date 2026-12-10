//----------------------------------------------------------------------//
// NyanFi																//
//  画像変換ダイアログ													//
//----------------------------------------------------------------------//
#include "Global.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "CvImgDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TCvImageDlg *CvImageDlg = nullptr;

namespace
{
int ValidItemIndex(TStrings *items, int index, int default_index = 0)
{
	if (index>=0 && index<items->Count) return index;
	return (default_index>=0 && default_index<items->Count)? default_index : -1;
}

const wchar_t *GetImageExtension(int format_index)
{
	static const wchar_t * const extensions[] = {L".bmp", L".jpg", L".png", L".gif", L".tif", L".hdp"};
	const int extension_count = sizeof(extensions) / sizeof(extensions[0]);
	return (format_index>=0 && format_index<extension_count)? extensions[format_index] : L"";
}
}

//---------------------------------------------------------------------------
__fastcall TCvImageDlg::TCvImageDlg(TComponent* Owner)
	: TForm(Owner),
	  fromClip(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TCvImageDlg::FormCreate(TObject *Sender)
{
	set_ComboBoxText(ScaleModeComboBox,
		L"縮小・拡大を行わない\n"
		L"倍率をパーセントで指定\n"
		L"縦横の長い方のサイズを指定\n"
		L"横サイズを指定\n"
		L"縦サイズを指定\n"
		L"指定サイズ内に収める\n"
		L"指定サイズにストレッチ\n"
		L"指定サイズに余白付きで収める\n"
		L"指定サイズに合わせて切り出し\n");

	set_ComboBoxText(YCrCbComboBox,
		L"デフォルト\n4:2:0\n4:2:2\n4:4:4\n");
	set_ComboBoxText(CmpModeComboBox,
		L"自動選択\n圧縮なし\nCCITT3圧縮\nCCITT4圧縮\nLZW圧縮\nRLE圧縮\nZIP圧縮\nLZWH差分圧縮\n");
	set_ComboBoxText(ChgNameComboBox,
		L"ファイル名の先頭に挿入\nファイル名主部の末尾に追加\n");

	ClipNameComboBox->Tag = CBTAG_HISTORY;
}
//---------------------------------------------------------------------------
void __fastcall TCvImageDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	if (fromClip) {
		Caption = L"クリップボード画像の変換/保存";
		SubPanel->Visible  = false;
		NamePanel->Visible = true;
		SttLabel->Caption  = EmptyStr;
		ClientHeight = MainPanel->Height + NamePanel->Height + BtnPanel->Height;

		IniFile->LoadComboBoxItems(ClipNameComboBox, L"CvClpNameHistory");
		ClipNameComboBox->Text = IniFile->ReadStrGen(L"CvClpFileName");
		if (ClipNameComboBox->CanFocus()) {
			ClipNameComboBox->SetFocus();
			ClipNameComboBox->SelStart = ClipNameComboBox->Text.Length();
		}
		(IniFile->ReadBoolGen(L"CvClpAutoRen")? ClipAutoBtn : ClipOWBtn)->Checked = true;
	}
	else {
		Caption = L"画像ファイルの変換" + TitleInf;
		SubPanel->Visible  = true;
		NamePanel->Visible = false;
		ClientHeight = MainPanel->Height + SubPanel->Height + BtnPanel->Height;

		NotUsePrvCheckBox->Checked = IniFile->ReadBoolGen(L"CvImgNotUsePreview");
		ChgNameComboBox->ItemIndex = ValidItemIndex(ChgNameComboBox->Items,
			IniFile->ReadIntGen(L"CvImgChgNameMode", 1), 1);
		ChgNameEdit->Text		   = IniFile->ReadStrGen(L"CvImgCngNameStr");
		KeepTimeCheckBox->Checked  = IniFile->ReadBoolGen(L"CVImgKeepTime");
	}

	ScaleOptComboBox->Items->Assign(InterpolationList);

	const UnicodeString pfx = fromClip? L"CvClp" : L"CvImg";
	CvFmtRadioGroup->ItemIndex = ValidItemIndex(CvFmtRadioGroup->Items,
		IniFile->ReadIntGen((pfx + L"Format").c_str()));
	const int quality = IniFile->ReadIntGen((pfx + L"JpgQuality").c_str(), 80);
	ImgQTrackBar->Position = (quality<ImgQTrackBar->Min)? ImgQTrackBar->Min :
							 (quality>ImgQTrackBar->Max)? ImgQTrackBar->Max : quality;
	YCrCbComboBox->ItemIndex = ValidItemIndex(YCrCbComboBox->Items,
		IniFile->ReadIntGen((pfx + L"JpgYCrCb").c_str(), 1), 1);
	CmpModeComboBox->ItemIndex = ValidItemIndex(CmpModeComboBox->Items,
		IniFile->ReadIntGen((pfx + L"TifCmpMode").c_str()));
	GrayScaleCheckBox->Checked	 = IniFile->ReadBoolGen((pfx + L"GrayScale").c_str());
	ScaleModeComboBox->ItemIndex = ValidItemIndex(ScaleModeComboBox->Items,
		IniFile->ReadIntGen((pfx + L"ScaleMode").c_str()));
	ScalePrm1Edit->Text 		 = IniFile->ReadIntGen( (pfx + L"ScalePrm1").c_str(),	100);
	ScalePrm2Edit->Text 		 = IniFile->ReadIntGen( (pfx + L"ScalePrm2").c_str(),	100);
	ScaleOptComboBox->ItemIndex = ValidItemIndex(ScaleOptComboBox->Items,
		IniFile->ReadIntGen((pfx + L"ScaleOpt").c_str()));

	ScaleModeComboBoxChange(NULL);
	CvFmtRadioGroupClick(NULL);

	MgnColPanel->Color = (TColor)IniFile->ReadIntGen( (pfx + L"MgnColor").c_str(),	clBlack);
}
//---------------------------------------------------------------------------
void __fastcall TCvImageDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	if (fromClip && ModalResult==mrOk) {
		const UnicodeString name = ClipNameComboBox->Text;
		if (name.IsEmpty() || !SameStr(name, ExtractFileName(name)) ||
			SameStr(name, L".") || SameStr(name, L".."))
		{
			msgbox_ERR(USTR_IllegalParam);
			Action = caNone;
			ModalResult = mrNone;
			if (ClipNameComboBox->CanFocus()) ClipNameComboBox->SetFocus();
			return;
		}
	}

	IniFile->SavePosInfo(this);

	if (fromClip) {
		if (ModalResult==mrOk) add_ComboBox_history(ClipNameComboBox);
		IniFile->SaveComboBoxItems(ClipNameComboBox, L"CvClpNameHistory");
		IniFile->WriteStrGen( L"CvClpFileName",	ClipNameComboBox->Text);
		IniFile->WriteBoolGen(L"CvClpAutoRen",	ClipAutoBtn->Checked);
	}
	else {
		IniFile->WriteBoolGen(L"CvImgNotUsePreview",	NotUsePrvCheckBox->Checked);
		IniFile->WriteIntGen( L"CvImgChgNameMode",		ChgNameComboBox->ItemIndex);
		IniFile->WriteStrGen( L"CvImgCngNameStr",		ChgNameEdit->Text);
		IniFile->WriteBoolGen(L"CVImgKeepTime",			KeepTimeCheckBox->Checked);
	}

	const UnicodeString pfx = fromClip? L"CvClp" : L"CvImg";
	IniFile->WriteIntGen( (pfx + L"Format").c_str(), 	CvFmtRadioGroup);
	IniFile->WriteIntGen( (pfx + L"JpgQuality").c_str(),ImgQTrackBar->Position);
	IniFile->WriteIntGen( (pfx + L"JpgYCrCb").c_str(),	YCrCbComboBox);
	IniFile->WriteIntGen( (pfx + L"TifCmpMode").c_str(),CmpModeComboBox);
	IniFile->WriteBoolGen((pfx + L"GrayScale").c_str(),	GrayScaleCheckBox);
	IniFile->WriteIntGen( (pfx + L"ScaleMode").c_str(),	ScaleModeComboBox);
	IniFile->WriteIntGen( (pfx + L"ScalePrm1").c_str(),	EditToInt(ScalePrm1Edit, 100));
	IniFile->WriteIntGen( (pfx + L"ScalePrm2").c_str(),	EditToInt(ScalePrm2Edit, 100));
	IniFile->WriteIntGen( (pfx + L"ScaleOpt").c_str(),	ScaleOptComboBox);
	IniFile->WriteIntGen( (pfx + L"MgnColor").c_str(),	MgnColPanel->Color);

	fromClip = false;
	TitleInf = EmptyStr;
}

//---------------------------------------------------------------------------
void __fastcall TCvImageDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
//出力形式の変更
//---------------------------------------------------------------------------
void __fastcall TCvImageDlg::CvFmtRadioGroupClick(TObject *Sender)
{
	const int idx = CvFmtRadioGroup->ItemIndex;
	ImgQLabel->Visible		 = idx==1 || idx==5;
	ImgQTrackBar->Visible	 = idx==1 || idx==5;
	YCrCbLabel->Visible 	 = idx==1;
	YCrCbComboBox->Visible	 = idx==1;
	YCrCbComboBox->Enabled	 = idx==1 && !GrayScaleCheckBox->Checked;
	CmpModeLabel->Visible	 = idx==4;
	CmpModeComboBox->Visible = idx==4;

	FextLabel->Caption = GetImageExtension(idx);

	if (fromClip) ClipNameComboBoxChange(NULL);
}
//---------------------------------------------------------------------------
void __fastcall TCvImageDlg::ImgQTrackBarChange(TObject *Sender)
{
	ImgQLabel->Caption = UnicodeString().sprintf(L"品質 %3d", ImgQTrackBar->Position);
}
//---------------------------------------------------------------------------
void __fastcall TCvImageDlg::GrayScaleCheckBoxClick(TObject *Sender)
{
	YCrCbComboBox->Enabled = (CvFmtRadioGroup->ItemIndex==1 && !GrayScaleCheckBox->Checked);
}

//---------------------------------------------------------------------------
//余白色の参照
//---------------------------------------------------------------------------
void __fastcall TCvImageDlg::RefMgnColBtnClick(TObject *Sender)
{
	UserModule->ColorDlg->Color = MgnColPanel->Color;
	if (UserModule->ColorDlg->Execute()) MgnColPanel->Color = UserModule->ColorDlg->Color;
}

//---------------------------------------------------------------------------
//縮小・拡大方法を変更
//---------------------------------------------------------------------------
void __fastcall TCvImageDlg::ScaleModeComboBoxChange(TObject *Sender)
{
	ScaleOptComboBox->Enabled = (ScaleModeComboBox->ItemIndex>0);

	UnicodeString lbl1, lbl2;

	switch (ScaleModeComboBox->ItemIndex) {
	case 1: lbl1 = L"倍率％";	break;
	case 2: lbl1 = L"サイズ";	break;
	case 3: lbl1 = L"横サイズ";	break;
	case 4: lbl1 = L"縦サイズ";	break;
	case 5: case 6: case 7: case 8:
		lbl1 = L"横サイズ";
		lbl2 = L"縦サイズ";
		break;
	}

	ScalePrm1Edit->Enabled = !lbl1.IsEmpty();
	ScalePrm2Edit->Enabled = !lbl2.IsEmpty();

	ScalePrm1Edit->EditLabel->Caption = lbl1;
	ScalePrm2Edit->EditLabel->Caption = lbl2;
}

//---------------------------------------------------------------------------
void __fastcall TCvImageDlg::ClipNameComboBoxChange(TObject *Sender)
{
	if (fromClip) {
		SttLabel->Caption =
			file_exists(DistPath + ClipNameComboBox->Text + FextLabel->Caption)?
				L"同名あり" : L"同名なし";
	}
}
//---------------------------------------------------------------------------

