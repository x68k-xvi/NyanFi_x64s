//----------------------------------------------------------------------//
// NyanFi																//
//  バージョン情報														//
//----------------------------------------------------------------------//
#include "Global.h"
#include "About.h"

//---------------------------------------------------------------------
#pragma resource "*.dfm"
TAboutBox *AboutBox = nullptr;

//---------------------------------------------------------------------
__fastcall TAboutBox::TAboutBox(TComponent* AOwner)
	: TForm(AOwner)
{
}
//---------------------------------------------------------------------------
void __fastcall TAboutBox::FormCreate(TObject *Sender)
{
	auto ico = std::make_unique<Graphics::TIcon>();
	HICON hIcon = (HICON)::LoadImage(HInstance, L"NYANFI_ICO", IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR);
	if (!hIcon) return;

	ico->Handle = hIcon;
	auto bmp = std::make_unique<Graphics::TBitmap>();
	bmp->Assign(ico.get());
	TImageCollectionItem *ip = ImageCollection1->Images->Add();
	TImageCollectionSourceItem *sp = ip->SourceImages->Add();
	sp->Image->Assign(bmp.get());
	VirtualImage1->ImageIndex = ImageCollection1->Images->Count - 1;
}
//---------------------------------------------------------------------------
void __fastcall TAboutBox::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	ListNyanBtn->Enabled = ScrMode==SCMD_FLIST;
	if (OKButton->CanFocus()) OKButton->SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TAboutBox::SupportURLClick(TObject *Sender)
{
	UnicodeString url = SupportURL->Caption.Trim();
	if (StartsText(L"https://", url) || StartsText(L"http://", url)) Execute_ex(url);
}
//---------------------------------------------------------------------------
void __fastcall TAboutBox::ListNyanBtnClick(TObject *Sender)
{
	HWND hWnd = Application->MainFormHandle;
	if (::IsWindow(hWnd)) {
		if (::IsIconic(hWnd)) ::SendMessage(hWnd, WM_SYSCOMMAND, SC_RESTORE, 0);
		const UnicodeString lbuf = L"-XListNyanFi_ED;XT;LS";
		COPYDATASTRUCT cd = {};
		cd.dwData = CPYDTID_OPTIONS;
		cd.cbData = sizeof(WideChar) * (lbuf.Length() + 1);
		cd.lpData = lbuf.c_str();
		::SendMessage(hWnd, WM_COPYDATA, (WPARAM)Handle, (LPARAM)&cd);
		Close();
	}
}
//---------------------------------------------------------------------------
