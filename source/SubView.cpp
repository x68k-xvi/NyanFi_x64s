//----------------------------------------------------------------------//
// NyanFi																//
//  サブビューア														//
//----------------------------------------------------------------------//
#include "usr_wic.h"
#include "usr_id3.h"
#include "Global.h"
#include "UserMdl.h"
#include "FileInfDlg.h"
#include "InpExDlg.h"
#include "SubView.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TSubViewer *SubViewer;

namespace {
//DXFの細線を間引かずに縮小する。元画像は回転・倍率計算のため保持する。
class TSubViewerImage : public TImage
{
private:
	bool SmoothBitmap;
	std::unique_ptr<Graphics::TBitmap> ScaledBitmap;

protected:
	void __fastcall Paint() override
	{
		Graphics::TBitmap *source = dynamic_cast<Graphics::TBitmap *>(Picture->Graphic);
		if (!SmoothBitmap || !source || source->Empty) {
			TImage::Paint();
			return;
		}

		TRect rc = DestRect();
		int w = rc.Width(), h = rc.Height();
		if (w<=0 || h<=0) return;
		if (w==source->Width && h==source->Height) {
			TImage::Paint();
			return;
		}

		if (!ScaledBitmap || ScaledBitmap->Width!=w || ScaledBitmap->Height!=h) {
			auto scaled = std::make_unique<Graphics::TBitmap>();
			//Fant（面積平均）で細線や文字を表示先の画素へ反映する。
			if (!WIC_resize_image(source, scaled.get(), 0.0, w, h, 3)) {
				TImage::Paint();
				return;
			}
			ScaledBitmap = std::move(scaled);
		}
		TGraphicControl::Canvas->Draw(rc.Left, rc.Top, ScaledBitmap.get());
	}

public:
	__fastcall TSubViewerImage(TComponent *owner) override : TImage(owner), SmoothBitmap(false) {}

	void __fastcall SetSmoothBitmap(bool value)
	{
		SmoothBitmap = value;
		ScaledBitmap.reset();
		Invalidate();
	}
};
}

//---------------------------------------------------------------------------
__fastcall TSubViewer::TSubViewer(TComponent* Owner)
	: TForm(Owner),
	  hasBitmap(false),
	  FitImage(false),
	  FittingWindow(false),
	  SizingWindow(false),
	  FitAreaWidth(0),
	  FitAreaHeight(0),
	  Opacity(100),
	  formFileInf(false),
	  isClip(false),
	  FImgLocked(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TSubViewer::FormCreate(TObject *Sender)
{
	hasBitmap = false;

	//DFMのレイアウトとイベントを引き継ぎ、DXF用の高品質縮小描画を追加する。
	TImage *old_image = Image1;
	auto image = std::make_unique<TSubViewerImage>(this);
	image->BoundsRect = old_image->BoundsRect;
	image->Align = old_image->Align;
	image->Center = old_image->Center;
	image->Proportional = old_image->Proportional;
	image->Stretch = old_image->Stretch;
	image->PopupMenu = old_image->PopupMenu;
	image->OnClick = old_image->OnClick;
	UnicodeString name = old_image->Name;
	old_image->Name = EmptyStr;
	Image1 = image.release();
	delete old_image;
	Image1->Name = name;
	Image1->Parent = ImgPanel;
}
//---------------------------------------------------------------------------
void __fastcall TSubViewer::FormShow(TObject *Sender)
{
	FitImage = false;
	//ファイル情報ダイアログと重ならないように初期化
	if (formFileInf && !IniFile->KeyExists(SCT_General, L"SubViewerFILeft")) {
		Top  = FileInfoDlg->Top;
		Left = FileInfoDlg->Left + FileInfoDlg->Width;
		IniFile->SavePosInfo(this, L"SubViewerFI");
	}

	IniFile->LoadPosInfo(this, false,
		(ScrMode==SCMD_TVIEW)? L"SubViewerTV" : (ScrMode==SCMD_IVIEW)? L"SubViewerIV" :
		formFileInf? L"SubViewerFI" : L"SubViewer");

	ImgPanel->Color = IniFile->ReadColGen(L"SubViewerBgCol",	col_bgImage);
	Color = ImgPanel->Color;

	FitImage = IniFile->ReadBoolGen(L"SubViewerFit", false);
	Image1->Stretch = false;
	Image1->Proportional = true;
	SetOpacity(IniFile->ReadIntGen(L"SubViewerOpacity", 100));
	FormResize(this);

	SetToolWinBorder(this);
}
//---------------------------------------------------------------------------
void __fastcall TSubViewer::FormHide(TObject *Sender)
{
	IniFile->SavePosInfo(this,
		(ScrMode==SCMD_TVIEW)? L"SubViewerTV" : (ScrMode==SCMD_IVIEW)? L"SubViewerIV" :
		formFileInf? L"SubViewerFI" : L"SubViewer");

	IniFile->WriteIntGen(L"SubViewerBgCol",	(int)ImgPanel->Color);
	IniFile->WriteBoolGen(L"SubViewerFit", FitImage);
	IniFile->WriteIntGen(L"SubViewerOpacity", Opacity);

	static_cast<TSubViewerImage *>(Image1)->SetSmoothBitmap(false);
	Image1->Picture->Assign(nullptr);
	Image1->Transparent = false;
	FileName	= EmptyStr;
	formFileInf = isClip = false;
	ImgLocked	= false;
	hasBitmap	= false;
	TitleInf = ZoomInf = EmptyStr;
	Caption = L"none";
}

//---------------------------------------------------------------------------
void __fastcall TSubViewer::FormResize(TObject *Sender)
{
	if (FittingWindow) return;
	FitAreaWidth = Image1->ClientWidth;
	FitAreaHeight = Image1->ClientHeight;
	if (FitImage && !SizingWindow) FitWindowToImage();
	UpdateCaption();
}
//---------------------------------------------------------------------------
//フィット表示中の手動リサイズでは、ドラッグした辺に合わせて縦横を連動させる
//---------------------------------------------------------------------------
void __fastcall TSubViewer::WmSizing(TMessage &msg)
{
	int p_w = Image1->Picture->Width;
	int p_h = Image1->Picture->Height;
	if (!FitImage || p_w<=0 || p_h<=0 || !msg.LParam) {
		TForm::Dispatch(&msg);
		return;
	}

	RECT *rc = reinterpret_cast<RECT *>(msg.LParam);
	int frame_w = Width - Image1->ClientWidth;
	int frame_h = Height - Image1->ClientHeight;
	int w = std::max(1, (int)(rc->right - rc->left) - frame_w);
	int h = std::max(1, (int)(rc->bottom - rc->top) - frame_h);
	bool by_width;
	switch (msg.WParam) {
	case WMSZ_LEFT:
	case WMSZ_RIGHT:
		by_width = true;
		break;
	case WMSZ_TOP:
	case WMSZ_BOTTOM:
		by_width = false;
		break;
	default:
		by_width = 1.0 * std::abs(w - Image1->ClientWidth) / p_w >=
			1.0 * std::abs(h - Image1->ClientHeight) / p_h;
		break;
	}

	//従来どおり原寸を上限とし、余白を作らず画像全体を表示する
	if (by_width) {
		w = std::min(w, p_w);
		h = std::max(1, (int)(1.0 * w * p_h / p_w + 0.5));
	}
	else {
		h = std::min(h, p_h);
		w = std::max(1, (int)(1.0 * h * p_w / p_h + 0.5));
	}

	//ドラッグしていない反対側の辺・角を固定する
	if (msg.WParam==WMSZ_LEFT || msg.WParam==WMSZ_TOPLEFT || msg.WParam==WMSZ_BOTTOMLEFT)
		rc->left = rc->right - w - frame_w;
	else
		rc->right = rc->left + w + frame_w;
	if (msg.WParam==WMSZ_TOP || msg.WParam==WMSZ_TOPLEFT || msg.WParam==WMSZ_TOPRIGHT)
		rc->top = rc->bottom - h - frame_h;
	else
		rc->bottom = rc->top + h + frame_h;

	SizingWindow = true;
	msg.Result = TRUE;
}
//---------------------------------------------------------------------------
//従来の表示倍率を保ち、画像の周囲の余白に合わせてウィンドウを縮める
//---------------------------------------------------------------------------
void __fastcall TSubViewer::FitWindowToImage()
{
	if (FittingWindow || FitAreaWidth<=0 || FitAreaHeight<=0) return;
	int w = FitAreaWidth;
	int h = FitAreaHeight;
	if (FitImage) {
		int p_w = Image1->Picture->Width;
		int p_h = Image1->Picture->Height;
		if (p_w<=0 || p_h<=0) return;
		w = std::min(p_w, FitAreaWidth);
		h = std::max(1, (int)(1.0 * w * p_h / p_w));
		if (h>FitAreaHeight) {
			h = FitAreaHeight;
			w = std::max(1, (int)(1.0 * h * p_w / p_h));
		}
	}

	FittingWindow = true;
	try {
		SetBounds(Left, Top, Width + w - Image1->ClientWidth,
			Height + h - Image1->ClientHeight);
	}
	catch (...) {
		FittingWindow = false;
		throw;
	}
	FittingWindow = false;
}
//---------------------------------------------------------------------------
void __fastcall TSubViewer::UpdateCaption()
{
	if (!TitleInf.IsEmpty() && Image1->Picture->Width>0 && Image1->Picture->Height>0) {
		ZoomInf.sprintf(L"  (%4.1f%%)", GetZoomRatio());
		Caption = TitleInf + ZoomInf;
	}
}

//---------------------------------------------------------------------------
//ズーム倍率(%)を取得
//---------------------------------------------------------------------------
double __fastcall TSubViewer::GetZoomRatio()
{
	int p_w = Image1->Picture->Width;
	int p_h = Image1->Picture->Height;
	if (p_w<=0 || p_h<=0) return 100.0;

	double ratio = std::min(1.0 * Image1->ClientWidth/p_w, 1.0 * Image1->ClientHeight/p_h);
	return std::min(1.0, ratio) * 100;
}

//---------------------------------------------------------------------------
//画像の描画
//---------------------------------------------------------------------------
void __fastcall TSubViewer::DrawImage(UnicodeString fnam)
{
	try {
		UnicodeString ex_str;
		if (isClip) {
			hasBitmap = false;
			if (!Clipboard()->HasFormat(CF_BITMAP)) Abort();
			Image1->Picture->Assign(Clipboard());
			Image1->Transparent = false;
			hasBitmap = true;
			FileName  = EmptyStr;
		}
		else {
			if (ImgLocked) return;
			hasBitmap = false;
			if (!file_exists(fnam)) Abort();

			UnicodeString fext = ExtractFileExt(fnam);
			if (test_GifExt(fext)) {
				auto gif_buf = std::make_unique<TGIFImage>();
				gif_buf->LoadFromFile(fnam);
				gif_buf->Animate	 = true;
				gif_buf->Transparent = true;
				Image1->Picture->Assign(gif_buf.get());
				Image1->Transparent = true;
			}
			else if (test_MetaExt(fext)) {
				auto meta_buf = std::make_unique<TMetafile>();
				meta_buf->LoadFromFile(fnam);
				Image1->Picture->Assign(meta_buf.get());
				Image1->Transparent = true;
			}
			else {
				auto bmp = std::make_unique<Graphics::TBitmap>();
				if (test_Mp3Ext(fext)) {
					if (!ID3_GetImage(fnam, bmp.get())) Abort();
				}
				else if (test_FlacExt(fext)) {
					if (!get_FlacImage(fnam, bmp.get())) Abort();
				}
				else if (test_FileExt(fext, FEXT_DXF + get_img_fext())) {
					//DXFはイメージビューアと同じ背景色を基準に、共通処理で反転設定を適用する。
					TColor bg = test_FileExt(fext, FEXT_DXF)? col_bgImage : ImgPanel->Color;
					int res = load_ImageFile(fnam, bmp.get(), WICIMG_PREVIEW, bg);
					if (res==0) Abort();

					if (test_ExifExt(fext)) {
						int ori = 0;
						ex_str	= get_ExifInfStr(fnam, &ori);
						//回転
						int rot = (ori==6)? 1 : (ori==3)? 2 : (ori==8)? 3 : 0;
						if (RotViewImg && rot>0 && res!=LOADED_BY_WIC) WIC_rotate_image(bmp.get(), rot);
					}
					else if (test_PngExt(fext))
						ex_str = get_PngInfStr(fnam);
					else if (SameText(fext, L".webp"))
						ex_str = get_WebpInfStr(fnam);

				}
				else if (test_FileExt(fext, FEXT_INDIVICO)) {
					bmp->SetSize(256, 256);
					TCanvas *cv = bmp->Canvas;
					cv->Brush->Color = ImgPanel->Color;
					cv->FillRect(Rect(0, 0, bmp->Width, bmp->Height));

					int size_lst[6] = {256, 128, 64, 48, 32, 16};
					for (int i=0; i<6; i++) {
						int size = size_lst[i];
						HICON hIcon = usr_SH->get_Icon(fnam, size);
						if (hIcon && size==size_lst[i]) {
							::DrawIconEx(cv->Handle,
								(bmp->Width - size)/2, (bmp->Height - size)/2,
								hIcon, size, size, 0, NULL, DI_NORMAL);
							::DestroyIcon(hIcon);
							break;
						}
					}
				}
				else Abort();

				Image1->Picture->Assign(bmp.get());
				Image1->Transparent = false;
				hasBitmap = true;
			}
			FileName = fnam;
		}

		static_cast<TSubViewerImage *>(Image1)->SetSmoothBitmap(
			!isClip && test_FileExt(get_extension(FileName), FEXT_DXF));

		//サイズ
		if (ex_str.IsEmpty() || ex_str.Pos(L" × ")==0) {
			ins_sep_cat(ex_str, L"  ", get_wd_x_hi_str(Image1->Picture->Width, Image1->Picture->Height));
		}

		if (isClip)
			TitleInf.sprintf(L"クリップボード  %s", ex_str.c_str());
		else
			TitleInf.sprintf(L"%s  %s", ExtractFileName(FileName).c_str(), ex_str.c_str());

		if (FitImage) FitWindowToImage();
		UpdateCaption();
	}
	catch (...) {
		static_cast<TSubViewerImage *>(Image1)->SetSmoothBitmap(false);
		Image1->Picture->Assign(nullptr);
		Image1->Transparent = false;
		FileName = EmptyStr;
		TitleInf = ZoomInf = EmptyStr;
		hasBitmap = false;
		Caption  = L"none";
	}
}

//---------------------------------------------------------------------------
//回転
//---------------------------------------------------------------------------
void __fastcall TSubViewer::RotateImage(int rn)
{
	if (Visible && hasBitmap) {
		auto bmp = std::make_unique<Graphics::TBitmap>();
		bmp->Assign(Image1->Picture->Bitmap);
		WIC_rotate_image(bmp.get(), rn);
		Image1->Picture->Bitmap->Assign(bmp.get());
		static_cast<TSubViewerImage *>(Image1)->SetSmoothBitmap(
			!isClip && test_FileExt(get_extension(FileName), FEXT_DXF));
		if (FitImage) FitWindowToImage();
		UpdateCaption();
	}
}

//---------------------------------------------------------------------------
//ロック
//---------------------------------------------------------------------------
void __fastcall TSubViewer::LockImage()
{
	if (Visible) ImgLocked = !ImgLocked;
}
//---------------------------------------------------------------------------
void __fastcall TSubViewer::SetImgLocked(bool Value)
{
	FImgLocked = Value;
	if (FImgLocked) SetToolWinBorder(this, true, clRed); else SetToolWinBorder(this);
}

//---------------------------------------------------------------------------
void __fastcall TSubViewer::Image1Click(TObject *Sender)
{
	Application->MainForm->SetFocus();
}

//---------------------------------------------------------------------------
void __fastcall TSubViewer::FormClick(TObject *Sender)
{
	Application->MainForm->SetFocus();
}

//---------------------------------------------------------------------------
//ポップアップメニュー
//---------------------------------------------------------------------------
void __fastcall TSubViewer::PopupMenu1Popup(TObject *Sender)
{
	LockItem->Checked = ImgLocked;
	FitItem->Checked = FitImage;
}
//---------------------------------------------------------------------------
//フィット表示
//---------------------------------------------------------------------------
void __fastcall TSubViewer::FitItemClick(TObject *Sender)
{
	if (!FitImage) {
		FitAreaWidth = Image1->ClientWidth;
		FitAreaHeight = Image1->ClientHeight;
	}
	FitImage = !FitImage;
	FitItem->Checked = FitImage;
	FitWindowToImage();
	UpdateCaption();
	Application->MainForm->SetFocus();
}
//---------------------------------------------------------------------------
//不透明度を設定
//---------------------------------------------------------------------------
void __fastcall TSubViewer::SetOpacity(int value)
{
	Opacity = std::clamp(value, 25, 100);
	AlphaBlendValue = (Opacity * 255 + 50) / 100;
	AlphaBlend = (Opacity<100);
}
//---------------------------------------------------------------------------
void __fastcall TSubViewer::OpacityItemClick(TObject *Sender)
{
	int value = inputbox_ex_n(L"サブビューアの不透明度", L"不透明度(25～100%)", IntToStr(Opacity), Opacity);
	SetOpacity(value);
	Application->MainForm->SetFocus();
}
//---------------------------------------------------------------------------
//背景色を設定
//---------------------------------------------------------------------------
void __fastcall TSubViewer::BgColItemClick(TObject *Sender)
{
	UserModule->ColorDlg->Color = Color;
	if (UserModule->ColorDlg->Execute()) {
		ImgPanel->Color = UserModule->ColorDlg->Color;
		if (!ImgLocked) Color = ImgPanel->Color;

		DrawImage(FileName);
	}
	Application->MainForm->SetFocus();
}
//---------------------------------------------------------------------------
//ロック
//---------------------------------------------------------------------------
void __fastcall TSubViewer::LockItemClick(TObject *Sender)
{
	ImgLocked = !ImgLocked;
	Repaint();
	Application->MainForm->SetFocus();
}

//---------------------------------------------------------------------------
//90度回転
//---------------------------------------------------------------------------
void __fastcall TSubViewer::RotateActionExecute(TObject *Sender)
{
	RotateImage(((TAction *)Sender)->Tag);
}
//---------------------------------------------------------------------------
void __fastcall TSubViewer::RotateActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = hasBitmap;
}
//---------------------------------------------------------------------------
