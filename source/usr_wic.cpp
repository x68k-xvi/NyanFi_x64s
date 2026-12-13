//----------------------------------------------------------------------//
// WIC 関連																//
//																		//
// ！スレッド毎に CoInitialize/CoUninitialize が必要					//
//----------------------------------------------------------------------//
#include "usr_file_ex.h"
#include "usr_wic.h"
#include <algorithm>
#include <cmath>
#include <limits>

//---------------------------------------------------------------------------
#pragma package(smart_init)

namespace {

//---------------------------------------------------------------------------
//WICソースを24bitビットマップへ安全にコピー
//---------------------------------------------------------------------------
template <class TWicSource>
void copy_WicSourceToBitmap(TWicSource &source, Graphics::TBitmap *o_bmp)
{
	if (!source.operator->() || !o_bmp) Abort();

	UINT width = 0;
	UINT height = 0;
	if (FAILED(source->GetSize(&width, &height)) || width==0 || height==0) Abort();
	if (width>static_cast<UINT>(std::numeric_limits<int>::max())
		|| height>static_cast<UINT>(std::numeric_limits<int>::max())
		|| width>std::numeric_limits<UINT>::max()/3)
		Abort();

	UINT stride = width * 3;
	if (height>std::numeric_limits<UINT>::max()/stride) Abort();
	UINT buffer_size = stride * height;
	auto buffer = std::make_unique<BYTE[]>(buffer_size);
	if (FAILED(source->CopyPixels(nullptr, stride, buffer_size, buffer.get()))) Abort();

	auto bitmap = std::make_unique<Graphics::TBitmap>();
	bitmap->PixelFormat = pf24bit;
	bitmap->SetSize(static_cast<int>(width), static_cast<int>(height));
	BYTE *src = buffer.get();
	for (UINT y=0; y<height; ++y, src+=stride) {
		::CopyMemory(bitmap->ScanLine[static_cast<int>(y)], src, stride);
	}
	o_bmp->Assign(bitmap.get());
}

//---------------------------------------------------------------------------
//WICソース(32bppBGRA)を背景色と合成して24bitビットマップへ安全にコピー
//---------------------------------------------------------------------------
template <class TWicSource>
void copy_WicSourceToBitmapBg(TWicSource &source, Graphics::TBitmap *o_bmp, TColor trans_bg,
	Graphics::TBitmap *mask)	//透過度の出力 (不要なら NULL、不透明な画像では空のまま)
{
	if (!source.operator->() || !o_bmp) Abort();

	UINT width = 0;
	UINT height = 0;
	if (FAILED(source->GetSize(&width, &height)) || width==0 || height==0) Abort();
	if (width>static_cast<UINT>(std::numeric_limits<int>::max())
		|| height>static_cast<UINT>(std::numeric_limits<int>::max())
		|| width>std::numeric_limits<UINT>::max()/4)
		Abort();

	UINT stride = width * 4;
	if (height>std::numeric_limits<UINT>::max()/stride) Abort();
	UINT buffer_size = stride * height;
	auto buffer = std::make_unique<BYTE[]>(buffer_size);
	if (FAILED(source->CopyPixels(nullptr, stride, buffer_size, buffer.get()))) Abort();

	int bg = ColorToRGB(trans_bg);
	unsigned int bg_r = GetRValue(bg), bg_g = GetGValue(bg), bg_b = GetBValue(bg);

	auto bitmap = std::make_unique<Graphics::TBitmap>();
	bitmap->PixelFormat = pf24bit;
	bitmap->SetSize(static_cast<int>(width), static_cast<int>(height));
	//透過度のマスク (0=不透明～255=透明)。透過のある画像だけ作る
	std::unique_ptr<Graphics::TBitmap> m_bmp;
	if (mask) {
		for (UINT i=3; i<buffer_size; i+=4) {
			if (buffer[i]!=255) {
				m_bmp = std::make_unique<Graphics::TBitmap>();
				m_bmp->PixelFormat = pf24bit;
				m_bmp->SetSize(static_cast<int>(width), static_cast<int>(height));
				break;
			}
		}
	}

	BYTE *src = buffer.get();
	for (UINT y=0; y<height; ++y, src+=stride) {
		BYTE *sp = src;
		BYTE *dp = (BYTE*)bitmap->ScanLine[static_cast<int>(y)];
		BYTE *mp = m_bmp? (BYTE*)m_bmp->ScanLine[static_cast<int>(y)] : nullptr;
		for(UINT x=0; x<width; ++x, sp+=4, dp+=3) {
			unsigned int a = sp[3];
			if (a==255) {
				dp[0] = sp[0];  dp[1] = sp[1];  dp[2] = sp[2];
			}
			else {
				unsigned int na = 255 - a;
				dp[0] = (BYTE)((sp[0]*a + bg_b*na + 127)/255);
				dp[1] = (BYTE)((sp[1]*a + bg_g*na + 127)/255);
				dp[2] = (BYTE)((sp[2]*a + bg_r*na + 127)/255);
			}
			if (mp) {
				mp[0] = mp[1] = mp[2] = (BYTE)(255 - a);
				mp += 3;
			}
		}
	}
	o_bmp->Assign(bitmap.get());
	if (m_bmp) mask->Assign(m_bmp.get());
}

//---------------------------------------------------------------------------
//Windows 標準のデコーダ (FEXT_WICSTD 側で扱う、または従来から対象外)
//	値は wincodec.h の CLSID_WIC～Decoder と同じ (CUR は wincodec.h に定義なし)
//---------------------------------------------------------------------------
const GUID WIC_StdDecoders[] = {
	{0x6b462062, 0x7cbf, 0x400d, {0x9f, 0xdb, 0x81, 0x3d, 0xd1, 0x0f, 0x27, 0x78}},	//BMP
	{0x389ea17b, 0x5078, 0x4cde, {0xb6, 0xef, 0x25, 0xc1, 0x51, 0x75, 0xc7, 0x51}},	//PNG (1)
	{0xe018945b, 0xaa86, 0x4008, {0x9b, 0xd4, 0x67, 0x77, 0xa1, 0xe4, 0x0c, 0x11}},	//PNG (2)
	{0xc61bfcdf, 0x2e0f, 0x4aad, {0xa8, 0xd7, 0xe0, 0x6b, 0xaf, 0xeb, 0xcd, 0xfe}},	//ICO
	{0x22696b76, 0x881b, 0x48d7, {0x88, 0xf0, 0xdc, 0x61, 0x11, 0xff, 0x9f, 0x0b}},	//CUR
	{0x9456a480, 0xe88b, 0x43ea, {0x9e, 0x73, 0x0b, 0x2d, 0x9b, 0x71, 0xb1, 0xca}},	//JPEG
	{0x381dda3c, 0x9ce9, 0x4834, {0xa2, 0x3e, 0x1f, 0x98, 0xf8, 0xfc, 0x52, 0xbe}},	//GIF
	{0xb54e85d9, 0xfe23, 0x499f, {0x8b, 0x88, 0x6a, 0xce, 0xa7, 0x13, 0x75, 0x2b}},	//TIFF
	{0xa26cec36, 0x234c, 0x4950, {0xae, 0x16, 0xe3, 0x4a, 0xac, 0xe7, 0x1d, 0x0d}},	//WMPhoto
	{0x9053699f, 0xa341, 0x429d, {0x9e, 0x90, 0xee, 0x43, 0x7c, 0xf8, 0x0c, 0x73}},	//DDS
	{0x981d9411, 0x909e, 0x42a7, {0x8f, 0x5d, 0xa7, 0x47, 0xff, 0x05, 0x2e, 0xdb}},	//DNG
};
//---------------------------------------------------------------------------
bool is_WicStdDecoder(const GUID &id)
{
	for(size_t i=0; i<sizeof(WIC_StdDecoders)/sizeof(WIC_StdDecoders[0]); i++) {
		if(::IsEqualGUID(id, WIC_StdDecoders[i])) return true;
	}
	return false;
}
//---------------------------------------------------------------------------
//拡張コーデックの情報を追加
//---------------------------------------------------------------------------
void add_WicExInfo(TStringList *lst, TStringList *x_lst,
	UnicodeString xstr, UnicodeString name, UnicodeString id)
{
	xstr = xstr.LowerCase();
	TStringDynArray x_buf = SplitString(xstr, L",");
	for(int j=0; j<x_buf.Length; j++) {
		UnicodeString x = Trim(x_buf[j]);
		if(!x.IsEmpty()) x_lst->Add(x);
	}
	if(lst) {
		lst->Add(xstr);
		lst->Add(L"  " + name);
		lst->Add(L"  " + id);
		lst->Add(EmptyStr);
	}
}
//---------------------------------------------------------------------------
//WIC のコンポーネント列挙で拡張コーデックを取得
//	ストアアプリ(MSIX)として入る WebP / HEIF / AVIF などのコーデックも得られる
//	戻り値: コーデック数 (列挙できなかった場合は -1)
//---------------------------------------------------------------------------
int WIC_enum_ex_codec(TStringList *lst, TStringList *x_lst)
{
	TComInterface<IWICImagingFactory> factory;
	if(FAILED(::CoCreateInstance(CLSID_WICImagingFactory, NULL,
		CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (LPVOID*)&factory)))
			return -1;

	IEnumUnknown *e_unk = nullptr;
	if(FAILED(factory->CreateComponentEnumerator(WICDecoder, WICComponentEnumerateDefault, &e_unk)) || !e_unk)
		return -1;

	int cnt = 0;
	IUnknown *unk = nullptr;
	ULONG n = 0;
	while(e_unk->Next(1, &unk, &n)==S_OK && unk) {
		IWICBitmapDecoderInfo *info = nullptr;
		if(SUCCEEDED(unk->QueryInterface(IID_IWICBitmapDecoderInfo, (LPVOID*)&info)) && info) {
			CLSID cls;
			if(SUCCEEDED(info->GetCLSID(&cls)) && !is_WicStdDecoder(cls)) {
				UnicodeString xstr, name;
				UINT len = 0;
				if(SUCCEEDED(info->GetFileExtensions(0, nullptr, &len)) && len>0) {
					auto buf = std::make_unique<WCHAR[]>(len);
					if(SUCCEEDED(info->GetFileExtensions(len, buf.get(), &len))) xstr = buf.get();
				}
				len = 0;
				if(SUCCEEDED(info->GetFriendlyName(0, nullptr, &len)) && len>0) {
					auto buf = std::make_unique<WCHAR[]>(len);
					if(SUCCEEDED(info->GetFriendlyName(len, buf.get(), &len))) name = buf.get();
				}
				if(!xstr.IsEmpty()) {
					add_WicExInfo(lst, x_lst, xstr, name, Sysutils::GUIDToString(cls));
					cnt++;
				}
			}
			info->Release();
		}
		unk->Release();
		unk = nullptr;
	}
	e_unk->Release();
	return cnt;
}
//---------------------------------------------------------------------------
//レジストリから拡張コーデックを取得 (従来の方法、列挙できない場合の代替)
//	ストアアプリとして入るコーデックはここには現れない
//---------------------------------------------------------------------------
int WIC_reg_ex_codec(TStringList *lst, TStringList *x_lst)
{
	int cnt = 0;
	auto reg = std::make_unique<TRegistry>();
	reg->RootKey = HKEY_CLASSES_ROOT;
	if (reg->OpenKeyReadOnly(L"CLSID\\{7ED96837-96F0-4812-B211-F13C24117ED3}\\Instance")) {
		UnicodeString key = reg->CurrentPath;
		UnicodeString tmp;

		auto id_lst = std::make_unique<TStringList>();
		reg->GetKeyNames(id_lst.get());
		reg->CloseKey();
		for (int i=0; i<id_lst->Count; i++) {
			if (reg->OpenKeyReadOnly(tmp.sprintf(L"%s\\%s", key.c_str(), id_lst->Strings[i].c_str()))) {
				id_lst->Strings[i] = reg->ReadString(L"CLSID");
				reg->CloseKey();
			}
		}

		for (int i=0; i<id_lst->Count; i++) {
			if (reg->OpenKeyReadOnly(tmp.sprintf(L"CLSID\\%s", id_lst->Strings[i].c_str()))) {
				add_WicExInfo(lst, x_lst, reg->ReadString(L"FileExtensions"),
					reg->ReadString(L"FriendlyName"), id_lst->Strings[i]);
				reg->CloseKey();
				cnt++;
			}
		}
	}
	return cnt;
}

}

//---------------------------------------------------------------------------
//WIC拡張コーデック一覧の取得
//---------------------------------------------------------------------------
int WIC_get_ex_list(
	TStringList *lst,		//情報一覧
	UnicodeString *fxstr)	//拡張子	(default = NULL);
{
	if (fxstr) fxstr->SetLength(0);

	auto x_lst = std::make_unique<TStringList>();	//拡張子リスト
	x_lst->Sorted = true;
	x_lst->Duplicates = System::Classes::dupIgnore;

	int cnt = WIC_enum_ex_codec(lst, x_lst.get());
	if(cnt<0) cnt = WIC_reg_ex_codec(lst, x_lst.get());

	if (fxstr && x_lst->Count>0) {
		for (int i=0; i<x_lst->Count; i++) *fxstr += x_lst->Strings[i];
		//PDF は除外
		*fxstr = ReplaceStr(*fxstr, L".pdf", EmptyStr);
	}
	return cnt;
}

//---------------------------------------------------------------------------
//メモリ内容を指定形式でデコードしてビットマップを取得
//---------------------------------------------------------------------------
bool WIC_get_from_memory(TMemoryStream *ms, Graphics::TBitmap *o_bmp, GUID fmt)
{
	if (!ms || !o_bmp || !ms->Memory || ms->Size<=0
		|| static_cast<unsigned __int64>(ms->Size)>std::numeric_limits<UINT>::max())
		return false;

	try {
		TComInterface<IWICImagingFactory>		factory;
		TComInterface<IWICStream>				stream;
		TComInterface<IWICBitmapDecoder>		decoder;
		TComInterface<IWICFormatConverter>		converter;
		TComInterface<IWICBitmapFrameDecode>	frame;

		if (FAILED(::CoCreateInstance(CLSID_WICImagingFactory, NULL,
			CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (LPVOID*)&factory)))
				Abort();

		if (FAILED(factory->CreateStream(&stream))) Abort();
		if (FAILED(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(ms->Memory),
			static_cast<DWORD>(ms->Size)))) Abort();

		if (FAILED(factory->CreateDecoderFromStream(stream, &fmt,
			WICDecodeMetadataCacheOnLoad, &decoder)))
				Abort();

		if (FAILED(decoder->GetFrame( 0, &frame))) Abort();
		if (FAILED(factory->CreateFormatConverter(&converter))) Abort();

		if (FAILED(converter->Initialize(frame,
			GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, NULL, 0.0f, WICBitmapPaletteTypeCustom)))
				Abort();

		copy_WicSourceToBitmap(converter, o_bmp);
		return true;
	}
	catch (...) {
		return false;
	}
}

//---------------------------------------------------------------------------
//ファイルから指定した種類のビットマップを取得
//---------------------------------------------------------------------------
bool WIC_load_image(UnicodeString fnam, Graphics::TBitmap *o_bmp,
	int img_type,		//default = WICIMG_PREVIEW
	TColor trans_bg,	//透過部分の背景色 (default = clNone : 透過を無視)
	Graphics::TBitmap *mask)	//透過度の出力 (default = NULL、trans_bg 指定時だけ有効)
{
	if (fnam.IsEmpty() || !o_bmp || img_type<WICIMG_FRAME || img_type>WICIMG_THUMBNAIL)
		return false;

	try {
		TComInterface<IWICImagingFactory>		factory;
		TComInterface<IWICBitmapDecoder>		decoder;
		TComInterface<IWICFormatConverter>		converter;
		TComInterface<IWICBitmapFrameDecode>	frame;
		TComInterface<IWICBitmapSource> 		preview;
		TComInterface<IWICBitmapSource>			thumbnail;

		if (FAILED(::CoCreateInstance(CLSID_WICImagingFactory, NULL,
			CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (LPVOID*)&factory)))
				Abort();

		if (FAILED(factory->CreateDecoderFromFilename(fnam.c_str(), NULL,
			GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)))
				Abort();

		if (FAILED(factory->CreateFormatConverter(&converter))) Abort();

		if (test_FileExt(get_extension(fnam), FEXT_FRAME_PRI) && img_type==WICIMG_PREVIEW)
			img_type = WICIMG_FRAME;

		//背景色指定時は 32bppBGRA で取得して合成
		bool alpha_bg = (trans_bg!=Graphics::clNone);
		WICPixelFormatGUID pix_fmt = (alpha_bg)? GUID_WICPixelFormat32bppBGRA : GUID_WICPixelFormat24bppBGR;

		for (int i=0; i<3; i++) {
			HRESULT res = S_FALSE;

			switch (img_type) {
			case WICIMG_THUMBNAIL: res = decoder->GetThumbnail(&thumbnail);	break;
			case WICIMG_PREVIEW:   res = decoder->GetPreview(&preview);		break;
			case WICIMG_FRAME:	   res = decoder->GetFrame(0, &frame);		break;
			default:			   Abort();
			}

			if (res==S_OK) {
				switch (img_type) {
				case WICIMG_THUMBNAIL:
					if (FAILED(converter->Initialize(thumbnail,
						pix_fmt, WICBitmapDitherTypeNone, NULL, 0.0f, WICBitmapPaletteTypeCustom)))
							Abort();
					break;
				case WICIMG_PREVIEW:
					if (FAILED(converter->Initialize(preview,
						pix_fmt, WICBitmapDitherTypeNone, NULL, 0.0f, WICBitmapPaletteTypeCustom)))
							Abort();
					break;
				default:
					if (FAILED(converter->Initialize(frame,
						pix_fmt, WICBitmapDitherTypeNone, NULL, 0.0f, WICBitmapPaletteTypeCustom)))
							Abort();
				}
				break;
			}
			else {
				switch (img_type) {
				case WICIMG_THUMBNAIL:	img_type = WICIMG_PREVIEW;	break;
				case WICIMG_PREVIEW:	img_type = WICIMG_FRAME;	break;
				default:				Abort();
				}
			}
		}

		if(alpha_bg)
			copy_WicSourceToBitmapBg(converter, o_bmp, trans_bg, mask);
		else
			copy_WicSourceToBitmap(converter, o_bmp);
		return true;
	}
	catch (...) {
		return false;
	}
}

//---------------------------------------------------------------------------
//ビットマップを指定形式でファイルに保存
//---------------------------------------------------------------------------
bool WIC_save_image(
	UnicodeString fnam,			//ファイル名(拡張子から形式を設定)
	Graphics::TBitmap *i_bmp,	//ビットマップ
								//！グレー保存する場合、WIC_grayscale_image でグレー化しておく
	int  jpg_q,					//jpeg 画質				(0～100 default = 100)
	int  jpg_ycrcb,				//jpeg サブサンプリング	(0～3	default = 0)
	bool grayscale,				//jpeg/PNG グレースケール(8bit)で保存
	int  tif_cmp)				//tiff 圧縮				(0～7   default = 0)
{
	if (fnam.IsEmpty() || !i_bmp || i_bmp->Empty) return false;

	UnicodeString fext = ExtractFileExt(fnam) + L".";
	GUID fmt;
	if		(ContainsText(L".BMP.", fext))			fmt = GUID_ContainerFormatBmp;
	else if (ContainsText(L".JPG.JPEG.JPE.", fext))	fmt = GUID_ContainerFormatJpeg;
	else if (ContainsText(L".PNG.", fext))			fmt = GUID_ContainerFormatPng;
	else if (ContainsText(L".GIF.", fext))			fmt = GUID_ContainerFormatGif;
	else if (ContainsText(L".TIF.", fext))			fmt = GUID_ContainerFormatTiff;
	else if (ContainsText(L".HDP.WDP.", fext))		fmt = GUID_ContainerFormatWmp;
	else return false;

	try {
		TComInterface<IWICImagingFactory>		factory;
		TComInterface<IWICStream>				stream;
		TComInterface<IWICBitmapEncoder>		encoder;
		TComInterface<IWICBitmap>				bitmap;
		TComInterface<IWICBitmapFrameEncode>	frame;
		TComInterface<IPropertyBag2>			properties;

		if (FAILED(::CoCreateInstance(CLSID_WICImagingFactory, NULL,
			CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (LPVOID*)&factory)))
				Abort();

		if (FAILED(factory->CreateStream(&stream)))							Abort();
		if (FAILED(stream->InitializeFromFilename(fnam.c_str(), GENERIC_WRITE))) Abort();
		if (FAILED(factory->CreateEncoder(fmt, NULL, &encoder)))			Abort();
		if (FAILED(encoder->Initialize(stream, WICBitmapEncoderNoCache)))	Abort();
		if (FAILED(encoder->CreateNewFrame(&frame, &properties)))			Abort();

		//オプション設定
		PROPBAG2 option = { 0 };
		VARIANT varValue;
		UnicodeString option_name;
		//Jpeg、HDP: 品質
		if (fmt==GUID_ContainerFormatJpeg || fmt==GUID_ContainerFormatWmp) {
			option_name = L"ImageQuality";
			option.pstrName = option_name.c_str();
			VariantInit(&varValue);
			varValue.vt 	= VT_R4;
			varValue.fltVal = static_cast<float>(std::min(std::max(jpg_q, 0), 100)/100.0);
			if (FAILED(properties->Write(1, &option, &varValue))) Abort();
		}
		//JpegP: YCrCb サブサンプリング
		if (fmt==GUID_ContainerFormatJpeg && jpg_ycrcb>=0 && jpg_ycrcb<=3) {
			option_name = L"JpegYCrCbSubsampling";
			option.pstrName = option_name.c_str();
			VariantInit(&varValue);
			varValue.vt 	= VT_UI1;
			varValue.bVal	= jpg_ycrcb;
			if (FAILED(properties->Write(1, &option, &varValue))) Abort();
		}
		//Tiff: 圧縮方法
		if (fmt==GUID_ContainerFormatTiff && tif_cmp>=0 && tif_cmp<=7) {
			option_name = L"TiffCompressionMethod";
			option.pstrName = option_name.c_str();
			VariantInit(&varValue);
			varValue.vt 	= VT_UI1;
			varValue.bVal	= tif_cmp;
			if (FAILED(properties->Write(1, &option, &varValue))) Abort();
		}

		if (FAILED(frame->Initialize(properties)))	Abort();

		//ソースからビットマップを作成
		if (FAILED(factory->CreateBitmapFromHBITMAP(
			i_bmp->Handle, NULL, WICBitmapIgnoreAlpha, &bitmap)))
				Abort();

		if ((fmt==GUID_ContainerFormatJpeg || fmt==GUID_ContainerFormatPng) && grayscale) {
			WICPixelFormatGUID pPixelFormat = GUID_WICPixelFormat8bppGray;
			if (FAILED(frame->SetPixelFormat(&pPixelFormat)))	Abort();
		}
		if (FAILED(frame->WriteSource(bitmap, 0)))	Abort();
		if (FAILED(frame->Commit()))				Abort();
		if (FAILED(encoder->Commit()))				Abort();
		return true;
	}
	catch (...) {
		return false;
	}
}

//---------------------------------------------------------------------------
//画像の縮小・拡大
//---------------------------------------------------------------------------
bool WIC_resize_image(
	Graphics::TBitmap *i_bmp,	//入力ビットマップ
	Graphics::TBitmap *o_bmp,	//出力ビットマップ
	float ratio,				//倍率		0.0 : 無効
	unsigned int s_wd,			//横サイズ	  0 : 無効
	unsigned int s_hi,			//縦サイズ
								//  倍率かサイズのいずれかを指定
	int s_opt)					//アルゴリズム
{
	if (!i_bmp || !o_bmp || i_bmp->Empty || !std::isfinite(ratio)
		|| (ratio<=0.0 && (s_wd==0 || s_hi==0)))
		return false;

	try {
		TComInterface<IWICImagingFactory>	factory;
		TComInterface<IWICBitmap>			bitmap;
		TComInterface<IWICBitmapScaler> 	scaler;

		if (FAILED(::CoCreateInstance(CLSID_WICImagingFactory, NULL,
			CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (LPVOID*)&factory)))
				Abort();

		//ソースからビットマップを作成
		auto source_bmp = std::make_unique<Graphics::TBitmap>();
		source_bmp->Assign(i_bmp);
		source_bmp->PixelFormat = pf24bit;
		if (FAILED(factory->CreateBitmapFromHBITMAP(
			source_bmp->Handle, NULL, WICBitmapIgnoreAlpha, &bitmap)))
				Abort();

		if (FAILED(factory->CreateBitmapScaler(&scaler))) Abort();

		//リサイズ
		UINT i_wd = 0;
		UINT i_hi = 0;
		if (ratio>0) {
			double width = i_bmp->Width * static_cast<double>(ratio);
			double height = i_bmp->Height * static_cast<double>(ratio);
			if (width<1.0 || height<1.0
				|| width>std::numeric_limits<int>::max()
				|| height>std::numeric_limits<int>::max())
				Abort();
			i_wd = static_cast<UINT>(width);
			i_hi = static_cast<UINT>(height);
		}
		else {
			if (s_wd>static_cast<UINT>(std::numeric_limits<int>::max())
				|| s_hi>static_cast<UINT>(std::numeric_limits<int>::max()))
				Abort();
			i_wd = s_wd;
			i_hi = s_hi;
		}

		WICBitmapInterpolationMode opt;
		switch (s_opt) {
		case 1:  opt = WICBitmapInterpolationModeLinear; break;				//バイリニア
		case 2:  opt = WICBitmapInterpolationModeCubic;	 break;				//バイキュービック
		case 3:  opt = WICBitmapInterpolationModeFant;	 break;				//ファントリサンプリング
		case 4:  opt = WICBitmapInterpolationModeHighQualityCubic; break;	//高品質バイキュービック
		default: opt = WICBitmapInterpolationModeNearestNeighbor;			//最近傍法
		}

		if (FAILED(scaler->Initialize(bitmap, i_wd, i_hi, opt))) Abort();

		copy_WicSourceToBitmap(scaler, o_bmp);
		return true;
	}
	catch (...) {
		return false;
	}
}

//---------------------------------------------------------------------------
//指定サイズに収まるように縮小・拡大、切り出し
//---------------------------------------------------------------------------
bool WIC_fit_trim_image(Graphics::TBitmap *i_bmp, Graphics::TBitmap *o_bmp,
	unsigned int s_wd,		//横サイズ
	unsigned int s_hi,		//縦サイズ
	int s_opt)				//アルゴリズム
{
	if (!i_bmp || !o_bmp || i_bmp->Empty || s_wd==0 || s_hi==0
		|| s_wd>static_cast<unsigned int>(std::numeric_limits<int>::max())
		|| s_hi>static_cast<unsigned int>(std::numeric_limits<int>::max()))
		return false;

	try {
		int target_wd = static_cast<int>(s_wd);
		int target_hi = static_cast<int>(s_hi);
		double r0 = 1.0 * i_bmp->Width / i_bmp->Height;
		double r1 = 1.0 * target_wd / target_hi;
		int i_wd, i_hi;
		if (r0<r1) {
			double height = std::ceil(target_wd * (1.0 * i_bmp->Height / i_bmp->Width));
			if (height>std::numeric_limits<int>::max()) return false;
			i_wd = target_wd;
			i_hi = static_cast<int>(height);
		}
		else {
			double width = std::ceil(target_hi * (1.0 * i_bmp->Width / i_bmp->Height));
			if (width>std::numeric_limits<int>::max()) return false;
			i_hi = target_hi;
			i_wd = static_cast<int>(width);
		}
		int xp = (i_wd - target_wd)/2;
		int yp = (i_hi - target_hi)/2;
		auto r_bmp = std::make_unique<Graphics::TBitmap>();
		if (WIC_resize_image(i_bmp, r_bmp.get(), 0.0, i_wd, i_hi, s_opt)) {
			auto result = std::make_unique<Graphics::TBitmap>();
			result->PixelFormat = pf24bit;
			result->SetSize(target_wd, target_hi);
			result->Canvas->CopyRect(Rect(0, 0, target_wd, target_hi), r_bmp->Canvas,
				Rect(xp, yp, xp + target_wd, yp + target_hi));
			o_bmp->Assign(result.get());
			return true;
		}
	}
	catch (...) {
		return false;
	}

	return false;
}

//---------------------------------------------------------------------------
//画像の回転・反転
//---------------------------------------------------------------------------
bool WIC_rotate_image(Graphics::TBitmap *i_bmp,
	int rot_opt)	//1:90/ 2:180/ 3:270(左に90)/ 4:左右反転/ 5:上下反転
{
	if (!i_bmp || i_bmp->Empty || rot_opt<1 || rot_opt>5) return false;

	try {
		TComInterface<IWICImagingFactory>		factory;
		TComInterface<IWICBitmap>				bitmap;
		TComInterface<IWICBitmapFlipRotator> 	rotator;

		if (FAILED(::CoCreateInstance(CLSID_WICImagingFactory, NULL,
			CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (LPVOID*)&factory)))
				Abort();

		//ソースからビットマップを作成
		auto source_bmp = std::make_unique<Graphics::TBitmap>();
		source_bmp->Assign(i_bmp);
		source_bmp->PixelFormat = pf24bit;
		if (FAILED(factory->CreateBitmapFromHBITMAP(source_bmp->Handle, NULL,
			WICBitmapIgnoreAlpha, &bitmap)))
				Abort();

		//回転
		if (FAILED(factory->CreateBitmapFlipRotator(&rotator))) Abort();
		WICBitmapTransformOptions opt;
		switch (rot_opt) {
		case  1: opt = WICBitmapTransformRotate90;	break;
		case  2: opt = WICBitmapTransformRotate180;	break;
		case  3: opt = WICBitmapTransformRotate270;	break;
		case  4: opt = WICBitmapTransformFlipHorizontal;	break;
		case  5: opt = WICBitmapTransformFlipVertical;		break;
		default: Abort();
		}
		if (FAILED(rotator->Initialize(bitmap, opt))) Abort();

		copy_WicSourceToBitmap(rotator, i_bmp);
		return true;
	}
	catch (...) {
		return false;
	}
}

//---------------------------------------------------------------------------
//グレースケール化
//---------------------------------------------------------------------------
bool WIC_grayscale_image(Graphics::TBitmap *i_bmp)
{
	if (!i_bmp || i_bmp->Empty) return false;

	try {
		TComInterface<IWICImagingFactory>		factory;
		TComInterface<IWICBitmap>				bitmap;
		TComInterface<IWICFormatConverter>		g_converter;
		TComInterface<IWICFormatConverter>		o_converter;

		if (FAILED(::CoCreateInstance(CLSID_WICImagingFactory, NULL,
			CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (LPVOID*)&factory)))
				Abort();

		//ソースからビットマップを作成
		if (FAILED(factory->CreateBitmapFromHBITMAP(i_bmp->Handle, NULL, WICBitmapIgnoreAlpha, &bitmap)))
			Abort();
		//グレースケールに変換
		if (FAILED(factory->CreateFormatConverter(&g_converter))) Abort();
		if (FAILED(g_converter->Initialize(bitmap,
			GUID_WICPixelFormat8bppGray, WICBitmapDitherTypeNone, NULL, 0.0f, WICBitmapPaletteTypeCustom)))
				Abort();
		//24bit BGR に変換
		if (FAILED(factory->CreateFormatConverter(&o_converter))) Abort();
		if (FAILED(o_converter->Initialize(g_converter,
			GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, NULL, 0.0f, WICBitmapPaletteTypeCustom)))
				Abort();

		copy_WicSourceToBitmap(o_converter, i_bmp);
		return true;
	}
	catch (...) {
		return false;
	}
}

//---------------------------------------------------------------------------
//画像のサイズを取得
//---------------------------------------------------------------------------
bool WIC_get_img_size(UnicodeString fnam, unsigned int *wd, unsigned int *hi)
{
	if (!wd || !hi) return false;
	*wd = 0;
	*hi = 0;
	if (fnam.IsEmpty()) return false;

	try {
		TComInterface<IWICImagingFactory>		factory;
		TComInterface<IWICBitmapDecoder>		decoder;
		TComInterface<IWICBitmapFrameDecode>	frame;

		if (FAILED(::CoCreateInstance(CLSID_WICImagingFactory, NULL,
			CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (LPVOID*)&factory)))
				Abort();

		if (FAILED(factory->CreateDecoderFromFilename(fnam.c_str(), NULL,
			GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)))
				Abort();

		if (FAILED(decoder->GetFrame(0, &frame))) Abort();
		UINT width = 0;
		UINT height = 0;
		if (FAILED(frame->GetSize(&width, &height)) || width==0 || height==0) Abort();
		*wd = width;
		*hi = height;
		return true;
	}
	catch (...) {
		return false;
	}
}
//---------------------------------------------------------------------------
