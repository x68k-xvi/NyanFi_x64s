//----------------------------------------------------------------------//
// Susie 64bit Plug-in (SPH) 操作クラス									//
//   NyanFi 15.66 32bit版 spiunit.cpp をベースに SPH 対応へ改変			//
//   ・*.SPH を読み込む												//
//   ・W 系 API を優先的に使用 (ANSI 変換層を廃止)						//
//   ・x64 でのポインタ切り詰めを修正									//
//----------------------------------------------------------------------//
#include "usr_str.h"
#include "usr_file_ex.h"
#include "usr_shell.h"
#include "usr_arc.h"
#include "scope_guard.h"
#include "spiunit.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
__fastcall TSpiList::TSpiList(): TList()
{
}

//---------------------------------------------------------------------------
//PEのインポートテーブルから依存DLL名を取得し、所在を調べる
//---------------------------------------------------------------------------
static UnicodeString ImportList(UnicodeString fnam)
{
	UnicodeString ret;
	HANDLE hf = INVALID_HANDLE_VALUE, hm = NULL;
	LPVOID base = NULL;
	try {
		hf = ::CreateFile(fnam.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
						  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
		if (hf==INVALID_HANDLE_VALUE) return L"(読み込めません)";
		hm = ::CreateFileMapping(hf, NULL, PAGE_READONLY, 0, 0, NULL);
		if (!hm) return L"(マップできません)";
		base = ::MapViewOfFile(hm, FILE_MAP_READ, 0, 0, 0);
		if (!base) return L"(マップできません)";

		PIMAGE_DOS_HEADER dos = (PIMAGE_DOS_HEADER)base;
		if (dos->e_magic != IMAGE_DOS_SIGNATURE) return L"(PEではありません)";
		PIMAGE_NT_HEADERS64 nt = (PIMAGE_NT_HEADERS64)((BYTE*)base + dos->e_lfanew);
		if (nt->Signature != IMAGE_NT_SIGNATURE) return L"(PEではありません)";

		DWORD rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
		if (!rva) return L"(インポートなし)";

		//RVA -> ファイルオフセット
		PIMAGE_SECTION_HEADER sec = IMAGE_FIRST_SECTION(nt);
		int nsec = nt->FileHeader.NumberOfSections;
		DWORD off = 0;
		for (int i=0; i<nsec; i++) {
			if (rva>=sec[i].VirtualAddress && rva<sec[i].VirtualAddress + sec[i].Misc.VirtualSize) {
				off = rva - sec[i].VirtualAddress + sec[i].PointerToRawData;
				break;
			}
		}
		if (!off) return L"(解析できません)";

		PIMAGE_IMPORT_DESCRIPTOR imp = (PIMAGE_IMPORT_DESCRIPTOR)((BYTE*)base + off);
		for (int i=0; imp[i].Name; i++) {
			DWORD nrva = imp[i].Name, noff = 0;
			for (int j=0; j<nsec; j++) {
				if (nrva>=sec[j].VirtualAddress && nrva<sec[j].VirtualAddress + sec[j].Misc.VirtualSize) {
					noff = nrva - sec[j].VirtualAddress + sec[j].PointerToRawData;
					break;
				}
			}
			if (!noff) continue;
			UnicodeString dnam = UnicodeString(AnsiString((char*)base + noff));
			HMODULE h = ::LoadLibraryEx(dnam.c_str(), NULL, LOAD_LIBRARY_AS_DATAFILE);
			ret += dnam + (h? L"[OK] " : L"[NG] ");
			if (h) ::FreeLibrary(h);
		}
	}
	catch(...) {
		ret += L"(例外)";
	}
	if (base) ::UnmapViewOfFile(base);
	if (hm) ::CloseHandle(hm);
	if (hf!=INVALID_HANDLE_VALUE) ::CloseHandle(hf);
	return ret;
}

//---------------------------------------------------------------------------
//プラグインを読み込む
//---------------------------------------------------------------------------
SpiUnit::SpiUnit(UnicodeString spidir)
{
	PlgList = new TSpiList();
	LoadLog = new TStringList();

	if (spidir.IsEmpty()) {
		LoadLog->Add(L"SpiDir が空です");
		return;
	}

	try {
		UnicodeString tmp;

		SpiDir = IncludeTrailingPathDelimiter(spidir);
		LoadLog->Add(L"dir : " + SpiDir);
		if (!DirectoryExists(SpiDir)) {
			LoadLog->Add(L"  ディレクトリが存在しません");
			return;
		}

		//拡張子の判定は自前で行う (マスクの大文字小文字の扱いを回避)
		TSearchOption opt = TSearchOption::soTopDirectoryOnly;
		TStringDynArray all = TDirectory::GetFiles(SpiDir, L"*.*", opt);
		tmp.sprintf(L"  ファイル数 %d", (int)all.Length);
		LoadLog->Add(tmp);

		for (int i=0; i<all.Length; ++i) {
			UnicodeString dllnam = all[i];
			if (!SameText(ExtractFileExt(dllnam), L".sph")) continue;

			LoadLog->Add(L"--- " + ExtractFileName(dllnam));

			//プラグイン自身のディレクトリを検索パスに含めて読み込む
			//(依存DLLが SpiDir に置かれている場合に必要)
			HMODULE handle = ::LoadLibraryEx(dllnam.c_str(), NULL,
											 LOAD_WITH_ALTERED_SEARCH_PATH);
			if (!handle) {
				DWORD le = ::GetLastError();
				tmp.sprintf(L"  LoadLibraryEx 失敗 GetLastError=%d", (int)le);
				LoadLog->Add(tmp);
				if (le==ERROR_MOD_NOT_FOUND) {
					LoadLog->Add(L"    依存DLLが見つかりません");
					LoadLog->Add(L"    " + ImportList(dllnam));
				}
				else if (le==ERROR_BAD_EXE_FORMAT) {
					LoadLog->Add(L"    32bit DLL の可能性があります");
				}
				//従来の検索パスでも試す
				handle = ::LoadLibrary(dllnam.c_str());
				if (!handle) continue;
				LoadLog->Add(L"  (通常の LoadLibrary では成功)");
			}

			spi_info *sp = new spi_info;
			sp->is_Arc  = false;
			sp->hDLL    = handle;
			sp->GetPluginInfo    = (SPI_GetPluginInfo)   ::GetProcAddress(handle, "GetPluginInfo");
			sp->GetPluginInfoW   = (SPI_GetPluginInfoW)  ::GetProcAddress(handle, "GetPluginInfoW");
			sp->IsSupported      = (SPI_IsSupported)     ::GetProcAddress(handle, "IsSupported");
			sp->IsSupportedW     = (SPI_IsSupportedW)    ::GetProcAddress(handle, "IsSupportedW");
			sp->GetPictureInfo   = (SPI_GetPictureInfo)  ::GetProcAddress(handle, "GetPictureInfo");
			sp->GetPictureInfoW  = (SPI_GetPictureInfoW) ::GetProcAddress(handle, "GetPictureInfoW");
			sp->GetPicture       = (SPI_GetPicture)      ::GetProcAddress(handle, "GetPicture");
			sp->GetPictureW      = (SPI_GetPictureW)     ::GetProcAddress(handle, "GetPictureW");
			sp->ConfigurationDlg = (SPI_ConfigurationDlg)::GetProcAddress(handle, "ConfigurationDlg");
			sp->GetArchiveInfo   = (SPI_GetArchiveInfo)  ::GetProcAddress(handle, "GetArchiveInfo");
			sp->GetArchiveInfoW  = (SPI_GetArchiveInfoW) ::GetProcAddress(handle, "GetArchiveInfoW");
			sp->GetFileInfo      = (SPI_GetFileInfo)     ::GetProcAddress(handle, "GetFileInfo");
			sp->GetFileInfoW     = (SPI_GetFileInfoW)    ::GetProcAddress(handle, "GetFileInfoW");
			sp->GetFile          = (SPI_GetFile)         ::GetProcAddress(handle, "GetFile");
			sp->GetFileW         = (SPI_GetFileW)        ::GetProcAddress(handle, "GetFileW");

			sp->ArcWriteOpenW      = (SPI_ArcWriteOpenW)     ::GetProcAddress(handle, "ArcWriteOpenW");
			sp->ArcWriteAddW       = (SPI_ArcWriteAddW)      ::GetProcAddress(handle, "ArcWriteAddW");
			sp->ArcWriteMkDirW     = (SPI_ArcWriteMkDirW)    ::GetProcAddress(handle, "ArcWriteMkDirW");
			sp->ArcWriteDeleteW    = (SPI_ArcWriteDeleteW)   ::GetProcAddress(handle, "ArcWriteDeleteW");
			sp->ArcWriteCloseW     = (SPI_ArcWriteCloseW)    ::GetProcAddress(handle, "ArcWriteCloseW");
			sp->ArcWriteErrorTextW = (SPI_ArcWriteErrorTextW)::GetProcAddress(handle, "ArcWriteErrorTextW");
			if (!sp->ArcWriteAddW || !sp->ArcWriteMkDirW || !sp->ArcWriteDeleteW
				|| !sp->ArcWriteCloseW || !sp->ArcWriteErrorTextW)
			{
				sp->ArcWriteOpenW = NULL;
			}
			sp->ArcWriteRmDirW  = (SPI_ArcWriteRmDirW) ::GetProcAddress(handle, "ArcWriteRmDirW");
			sp->ArcWriteRenameW = (SPI_ArcWriteRenameW)::GetProcAddress(handle, "ArcWriteRenameW");

			UnicodeString ex;
			if (sp->GetPluginInfoW)  ex += L"GetPluginInfoW ";
			if (sp->GetPluginInfo)   ex += L"GetPluginInfo ";
			if (sp->IsSupportedW)    ex += L"IsSupportedW ";
			if (sp->IsSupported)     ex += L"IsSupported ";
			if (sp->GetArchiveInfoW) ex += L"GetArchiveInfoW ";
			if (sp->GetArchiveInfo)  ex += L"GetArchiveInfo ";
			if (sp->GetFileInfoW)    ex += L"GetFileInfoW ";
			if (sp->GetFileW)        ex += L"GetFileW ";
			if (sp->GetPictureW)     ex += L"GetPictureW ";
			if (sp->GetPicture)      ex += L"GetPicture ";
			if (sp->ArcWriteOpenW)   ex += L"ArcWrite ";
			LoadLog->Add(L"  export: " + ex);

			//---- 各種情報を取得 ----------------------------------------
			//	buflen の単位 (文字数/バイト数) が仕様上あいまいなため
			//	十分大きい値を渡し、戻り値ではなく書き込まれた内容で判定する
			UnicodeString istr[4];
			for (int k=0; k<4; k++) {
				int rw = -1, ra = -1;
				if (sp->GetPluginInfoW) {
					wchar_t wbuf[512];
					::ZeroMemory(wbuf, sizeof(wbuf));
					rw = (*sp->GetPluginInfoW)(k, wbuf, 256);
					if (wbuf[0]) istr[k] = UnicodeString(wbuf);
				}
				if (istr[k].IsEmpty() && sp->GetPluginInfo) {
					char abuf[512];
					::ZeroMemory(abuf, sizeof(abuf));
					ra = (*sp->GetPluginInfo)(k, abuf, 256);
					if (abuf[0]) istr[k] = UnicodeString(AnsiString(abuf));
				}
				tmp.sprintf(L"  info[%d] W=%d A=%d \"%s\"", k, rw, ra, istr[k].c_str());
				LoadLog->Add(tmp);
			}

			UnicodeString vt = istr[0];
			bool ok = false;

			if (vt.Length()>=4) {
				sp->FileName = dllnam;
				sp->VerType  = vt.SubString(1, 4);
				sp->FileInfo = istr[1];
				sp->FileExt  = istr[2];
				sp->FileType = istr[3];

				UnicodeString kind = vt.SubString(3, 2);		//"IN" or "AM"

				//画像型
				if (SameText(kind, L"IN")) {
					if (sp->GetPictureW || sp->GetPicture) {
						sp->is_Arc = false;
						ok = true;
					}
					else LoadLog->Add(L"  却下: 画像型だが GetPicture が無い");
				}
				//書庫型
				else if (SameText(kind, L"AM")) {
					if ((sp->GetArchiveInfoW || sp->GetArchiveInfo) &&
						(sp->GetFileW        || sp->GetFile)) {
						sp->is_Arc = true;
						//アーカイバDLLが対応している形式は除外
						TStringDynArray xlst = split_strings_semicolon(sp->FileExt);
						bool dup = false;
						for (int j=0; j<xlst.Length; j++) {
							UnicodeString fext = ReplaceStr(ExtractFileExt(xlst[j]), "*", EmptyStr);
							if (test_FileExt(fext, FEXT_ZIP FEXT_7Z FEXT_LHA FEXT_CAB FEXT_TAR FEXT_RAR FEXT_ISO)) {
								dup = true;
								LoadLog->Add(L"  却下: アーカイバDLLと重複 " + fext);
								break;
							}
						}
						ok = !dup;
					}
					else LoadLog->Add(L"  却下: 書庫型だが GetArchiveInfo/GetFile が無い");
				}
				else {
					LoadLog->Add(L"  却下: 未知の種別 " + vt);
				}
			}
			else {
				LoadLog->Add(L"  却下: 種別文字列を取得できない");
			}

			if (ok) {
				PlgList->Add(sp);
				LoadLog->Add(L"  => 登録 " + sp->VerType + L" " + sp->FileExt);
			}
			else {
				::FreeLibrary(handle);
				delete sp;
			}
		}

		tmp.sprintf(L"登録数 %d", PlgList->Count);
		LoadLog->Add(tmp);
	}
	catch(...) {
		LoadLog->Add(L"例外が発生しました");
		return;
	}
}

//---------------------------------------------------------------------------
SpiUnit::~SpiUnit()
{
	for (int i=0; i<PlgList->Count; i++) {
		::FreeLibrary(PlgList->Items[i]->hDLL);
		delete PlgList->Items[i];
	}
	delete PlgList;
	delete LoadLog;
}

//---------------------------------------------------------------------------
//対応拡張子かチェック
//---------------------------------------------------------------------------
bool SpiUnit::TestFExt(UnicodeString fext, bool is_arc)
{
	if (fext.IsEmpty() || SameStr(fext, ".")) return false;
	if (!StartsStr('.', fext)) fext.Insert(".", 1);

	bool found = false;
	for (int i=0; i<PlgList->Count; i++) {
		spi_info *sp = PlgList->Items[i];
		if (is_arc && !sp->is_Arc) continue;
		if (!is_arc && sp->is_Arc) continue;
		if (test_FileExt(fext, ReplaceStr(ReplaceStr(sp->FileExt, "*", EmptyStr), ";", "."))) {
			found = true; break;
		}
	}
	return found;
}

//---------------------------------------------------------------------------
//対応画像拡張子のリストを取得
//---------------------------------------------------------------------------
UnicodeString SpiUnit::GetImgFExt()
{
	UnicodeString ret_str;
	for (int i=0; i<PlgList->Count; i++) {
		spi_info *sp = PlgList->Items[i];
		if (sp->is_Arc) continue;
		ret_str += ReplaceStr(ReplaceStr(sp->FileExt, "*", EmptyStr), ";", EmptyStr);
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//対応するプラグインを探す
//---------------------------------------------------------------------------
spi_info* SpiUnit::FindPlugin(UnicodeString fnam, bool is_arc)
{
	if (!FileExists(fnam)) return NULL;
	if (PlgList->Count==0) return NULL;

	UnicodeString fext = ExtractFileExt(fnam);
	if (fext.IsEmpty() || SameStr(fext, ".")) return NULL;

	spi_info *r_sp = NULL;

	//書庫系はまず拡張子でチェック
	if (is_arc) {
		for (int i=0; i<PlgList->Count; i++) {
			spi_info *sp = PlgList->Items[i];
			if (sp->is_Arc && ContainsText(sp->FileExt, fext)) {
				r_sp = sp; break;
			}
		}
		if (r_sp) return r_sp;
	}

	try {
		//ファイルの先頭2KBを読み込む
		std::unique_ptr<TFileStream> fs(new TFileStream(fnam, fmOpenRead | fmShareDenyNone));
		std::unique_ptr<char[]> fbuf(new char[SPI_CHECKSIZE]);
		::ZeroMemory(fbuf.get(), SPI_CHECKSIZE);
		//※32bit版では DWORD にキャストしていたが x64 では切り詰められるため
		//　必ずポインタ幅で渡すこと
		DWORD_PTR dw = (DWORD_PTR)(fbuf.get());
		if (fs->Read(fbuf.get(), SPI_CHECKSIZE)>0) {
			//プラグインを探す
			for (int i=0; i<PlgList->Count; i++) {
				spi_info *sp = PlgList->Items[i];
				if (is_arc && !sp->is_Arc) continue;
				if (!is_arc && sp->is_Arc) continue;

				int res;
				if (sp->IsSupportedW) {
					res = (*sp->IsSupportedW)(fnam.c_str(), dw);
				}
				else {
					AnsiString anam = AnsiString(fnam);
					res = (*sp->IsSupported)(anam.c_str(), dw);
				}
				if (res != 0) {
					r_sp = sp; break;
				}
			}
		}
		return r_sp;
	}
	catch(...) {
		return NULL;
	}
}

//---------------------------------------------------------------------------
//画像のサイズを取得
//---------------------------------------------------------------------------
bool SpiUnit::GetImgSize(UnicodeString fnam, unsigned int *w, unsigned int *h)
{
	if (!FileExists(fnam) || !w || !h) return false;

	try {
		spi_info *sp = FindPlugin(fnam);
		if (!sp) throw Exception(EmptyStr);

		pic_info pinf;
		::ZeroMemory(&pinf, sizeof(pinf));

		int res;
		if (sp->GetPictureInfoW) {
			res = (*sp->GetPictureInfoW)(fnam.c_str(), 0, 0, &pinf);
		}
		else if (sp->GetPictureInfo) {
			AnsiString anam = AnsiString(fnam);
			res = (*sp->GetPictureInfo)(anam.c_str(), 0, 0, &pinf);
		}
		else {
			throw Exception(EmptyStr);
		}
		if (res!=0) throw Exception(EmptyStr);

		*w = (unsigned int)pinf.width;
		*h = (unsigned int)pinf.height;
		return true;
	}
	catch(...) {
		return false;
	}
}

//---------------------------------------------------------------------------
//画像をビットマップに読み込む
//	trans_bg : 透過部分に敷く背景色 (clNone ならアルファを無視)
//	mask     : 透過度の出力 (不要なら NULL、不透明な画像では変更しない)
//---------------------------------------------------------------------------
bool SpiUnit::LoadImage(UnicodeString fnam, Graphics::TBitmap *bmp,
						spi_info *sp, TColor trans_bg, Graphics::TBitmap *mask)
{
	if (PlgList->Count==0) return false;

	HANDLE bmp_inf = NULL, bmp_dat = NULL;
	bool locked_inf = false, locked_dat = false;

	try {
		//対応しているプラグインを探す
		if (!sp) sp = FindPlugin(fnam);
		if (!sp) Abort();

		int res;
		if (sp->GetPictureW) {
			res = (*sp->GetPictureW)(fnam.c_str(), 0, 0, &bmp_inf, &bmp_dat, NULL, 0);
		}
		else if (sp->GetPicture) {
			AnsiString anam = AnsiString(fnam);
			res = (*sp->GetPicture)(anam.c_str(), 0, 0, &bmp_inf, &bmp_dat, NULL, 0);
		}
		else {
			Abort();
		}
		if (res!=0 || !bmp_inf || !bmp_dat) Abort();

		BITMAPINFO *p_inf = (BITMAPINFO*)::LocalLock(bmp_inf);	locked_inf = (p_inf!=NULL);
		BYTE	   *p_dat = (BYTE*)::LocalLock(bmp_dat);		locked_dat = (p_dat!=NULL);
		if (!p_inf || !p_dat) Abort();

		BITMAPINFOHEADER *bih = &p_inf->bmiHeader;
		int  wd  = (int)bih->biWidth;
		int  hraw = (int)bih->biHeight;
		int  hi  = (hraw<0)? -hraw : hraw;		//トップダウンDIBは負値
		bool top_down = (hraw<0);
		int  bpp = (int)bih->biBitCount;
		if (wd<=0 || hi<=0) Abort();

		bmp->PixelFormat = pf24bit;
		bmp->SetSize(wd, hi);

		//---- 32bpp は自前で展開する -----------------------------------
		//	SetDIBits だとアルファが落ちるか、全面が透過扱いになって
		//	真っ黒/真っ白になることがある
		if (bpp==32 && (bih->biCompression==BI_RGB || bih->biCompression==BI_BITFIELDS)) {

			//BI_BITFIELDS の場合はマスクが標準の BGRA 並びかを確認
			bool std_order = true;
			if (bih->biCompression==BI_BITFIELDS) {
				DWORD *msk = (DWORD*)((BYTE*)p_inf + bih->biSize);
				std_order = (msk[0]==0x00FF0000 && msk[1]==0x0000FF00 && msk[2]==0x000000FF);
			}

			if (std_order) {
				size_t stride = (size_t)wd * 4;		//32bppは常に4バイト境界

				//アルファが全て 0 のプラグインが多いので不透明とみなす
				bool has_alpha = false;
				for (int y=0; y<hi && !has_alpha; y++) {
					BYTE *s = p_dat + (size_t)y * stride + 3;
					for (int x=0; x<wd; x++, s+=4) {
						if (*s) { has_alpha = true; break; }
					}
				}

				BYTE bg_b=0, bg_g=0, bg_r=0;
				bool use_bg = (has_alpha && trans_bg!=Graphics::clNone);
				if (use_bg) {
					COLORREF cr = ::ColorToRGB(trans_bg);
					bg_r = GetRValue(cr);  bg_g = GetGValue(cr);  bg_b = GetBValue(cr);
				}

				for (int y=0; y<hi; y++) {
					//ボトムアップDIBは行順が逆
					int sy = top_down? y : (hi - 1 - y);
					BYTE *s = p_dat + (size_t)sy * stride;
					BYTE *d = (BYTE*)bmp->ScanLine[y];
					if (!use_bg) {
						for (int x=0; x<wd; x++, s+=4, d+=3) {
							d[0] = s[0];  d[1] = s[1];  d[2] = s[2];
						}
					}
					else {
						for (int x=0; x<wd; x++, s+=4, d+=3) {
							unsigned a = s[3];
							if (a==255) {
								d[0] = s[0];  d[1] = s[1];  d[2] = s[2];
							}
							else {
								unsigned ia = 255 - a;
								d[0] = (BYTE)((s[0]*a + bg_b*ia) / 255);
								d[1] = (BYTE)((s[1]*a + bg_g*ia) / 255);
								d[2] = (BYTE)((s[2]*a + bg_r*ia) / 255);
							}
						}
					}
				}
				//透過度のマスク (0=不透明～255=透明)
				if (use_bg && mask) {
					auto m_bmp = std::make_unique<Graphics::TBitmap>();
					m_bmp->PixelFormat = pf24bit;
					m_bmp->SetSize(wd, hi);
					bool transparent = false;
					for (int y=0; y<hi; y++) {
						int sy = top_down? y : (hi - 1 - y);
						BYTE *s = p_dat + (size_t)sy * stride + 3;
						BYTE *d = (BYTE*)m_bmp->ScanLine[y];
						for (int x=0; x<wd; x++, s+=4, d+=3) {
							d[0] = d[1] = d[2] = (BYTE)(255 - *s);
							if (*s!=255) transparent = true;
						}
					}
					if (transparent) mask->Assign(m_bmp.get());
				}
				goto done;
			}
		}

		//---- それ以外は DIB をそのまま描画 ----------------------------
		//	SetDIBits は「DCに選択されているビットマップ」に対しては
		//	動作が未定義。load_ImageFile は Canvas を掴んでから呼ぶので
		//	SetDIBitsToDevice で DC に描き込む。トップダウンDIBの扱いも
		//	こちらが面倒を見てくれる。
		{
			int ret = ::SetDIBitsToDevice(bmp->Canvas->Handle,
							0, 0, wd, hi, 0, 0, 0, hi, p_dat, p_inf, DIB_RGB_COLORS);
			if (ret<=0) Abort();
		}

done:
		::LocalUnlock(bmp_inf);	locked_inf = false;
		::LocalUnlock(bmp_dat);	locked_dat = false;
		::LocalFree(bmp_inf);	bmp_inf = NULL;
		::LocalFree(bmp_dat);	bmp_dat = NULL;
		return true;
	}
	catch(...) {
		if (locked_inf) ::LocalUnlock(bmp_inf);
		if (locked_dat) ::LocalUnlock(bmp_dat);
		if (bmp_inf) ::LocalFree(bmp_inf);
		if (bmp_dat) ::LocalFree(bmp_dat);
		return false;
	}
}
//---------------------------------------------------------------------------
//書き込みに対応したプラグインの書庫か
//---------------------------------------------------------------------------
bool SpiUnit::CanWrite(UnicodeString arc_file)
{
	if(!TestFExt(get_extension(arc_file), true)) return false;
	spi_info *sp = FindPlugin(arc_file, true);
	return sp && sp->ArcWriteOpenW;
}

//---------------------------------------------------------------------------
bool SpiUnit::CanRename(UnicodeString arc_file)
{
	if(!CanWrite(arc_file)) return false;
	spi_info *sp = FindPlugin(arc_file, true);
	return sp && sp->ArcWriteRmDirW && sp->ArcWriteRenameW;
}
//---------------------------------------------------------------------------
bool SpiUnit::SaveItem(UnicodeString arc_file, const spi_item &item, UnicodeString dst_nam)
{
	try {
		spi_info *sp = FindPlugin(arc_file, true);	if (!sp) Abort();
		if(!ExtractToFile(sp, arc_file, item, dst_nam)) return false;
		std::unique_ptr<TFileStream> fs(new TFileStream(dst_nam, fmOpenRead | fmShareDenyNone));
		return fs->Size==item.size;
	}
	catch(...) {
		return false;
	}
}

//---------------------------------------------------------------------------
//書庫への書き込み
//---------------------------------------------------------------------------
SpiWriter::~SpiWriter()
{
	if(Handle) (*Plugin->ArcWriteCloseW)(Handle, 0);
}
//---------------------------------------------------------------------------
bool SpiWriter::Check(int res)
{
	ErrMsg = EmptyStr;
	if(res==0) return true;
	wchar_t buf[256] = {};
	(*Plugin->ArcWriteErrorTextW)(res, buf, 255);
	ErrMsg = buf;
	return false;
}
//---------------------------------------------------------------------------
bool SpiWriter::Open(SpiUnit *spi, UnicodeString arc_file)
{
	if(Handle || !spi || !spi->CanWrite(arc_file)) return false;
	Plugin = spi->FindPlugin(arc_file, true);
	void *h = NULL;
	if(!Check((*Plugin->ArcWriteOpenW)(arc_file.c_str(), &h))) return false;
	Handle = h;
	return Handle!=NULL;
}
//---------------------------------------------------------------------------
bool SpiWriter::AddFile(UnicodeString path, UnicodeString src_file, bool overwrite)
{
	return Handle && Check((*Plugin->ArcWriteAddW)(Handle, path.c_str(), src_file.c_str(), overwrite? 1 : 0));
}
//---------------------------------------------------------------------------
bool SpiWriter::MakeDir(UnicodeString path, UnicodeString src_dir)
{
	return Handle && Check((*Plugin->ArcWriteMkDirW)(Handle, path.c_str(), src_dir.c_str()));
}
//---------------------------------------------------------------------------
bool SpiWriter::Delete(UnicodeString path)
{
	return Handle && Check((*Plugin->ArcWriteDeleteW)(Handle, path.c_str()));
}
//---------------------------------------------------------------------------
bool SpiWriter::RemoveDir(UnicodeString path)
{
	return Handle && Plugin->ArcWriteRmDirW && Check((*Plugin->ArcWriteRmDirW)(Handle, path.c_str()));
}
//---------------------------------------------------------------------------
bool SpiWriter::Rename(UnicodeString from, UnicodeString to)
{
	return Handle && Plugin->ArcWriteRenameW && Check((*Plugin->ArcWriteRenameW)(Handle, from.c_str(), to.c_str()));
}
//---------------------------------------------------------------------------
bool SpiWriter::Close()
{
	if(!Handle) return false;
	void *h = Handle;
	Handle = NULL;
	return Check((*Plugin->ArcWriteCloseW)(h, 1));
}

//---------------------------------------------------------------------------
//書庫内の全項目を取得
//---------------------------------------------------------------------------
bool SpiUnit::GetItems(UnicodeString arc_file, std::vector<spi_item> &items)
{
	items.clear();
	try {
		spi_info *sp = FindPlugin(arc_file, true);	if (!sp) Abort();

		HLOCAL lphInfo = NULL;
		fileInfo  *pinf  = NULL;
		fileInfoW *pinfW = NULL;
		if(sp->GetArchiveInfoW) {
			if((*sp->GetArchiveInfoW)(arc_file.c_str(), 0, 0, &lphInfo)!=0) Abort();
			pinfW = reinterpret_cast<fileInfoW *>(lphInfo);
		}
		else {
			if((*sp->GetArchiveInfo)(AnsiString(arc_file).c_str(), 0, 0, &lphInfo)!=0) Abort();
			pinf = reinterpret_cast<fileInfo *>(lphInfo);
		}
		if(!lphInfo) Abort();
		//プラグインが確保した一覧は呼び出し側で解放する
		SCOPE_EXIT(
		::LocalFree(lphInfo);
		);

		for(int f_idx=0; ; f_idx++) {
			UnicodeString fnam, pnam;
			spi_item item;
			if(pinfW) {
				fileInfoW *ipW = &pinfW[f_idx];	if(ipW->method[0]=='\0') break;
				fnam = ipW->filename;
				pnam = ipW->path;
				item.size	  = (__int64)ipW->filesize;
				item.time	  = (time_t)ipW->timestamp;
				item.position = (INT_PTR)ipW->position;
			}
			else {
				fileInfo *ip = &pinf[f_idx];	if(ip->method[0]=='\0') break;
				fnam = UnicodeString(AnsiString(ip->filename));
				pnam = UnicodeString(AnsiString(ip->path));
				item.size	  = (__int64)ip->filesize;
				item.time	  = (time_t)ip->timestamp;
				item.position = (INT_PTR)ip->position;
			}

			//filename が空の項目はディレクトリ
			item.is_dir = fnam.IsEmpty();
			UnicodeString name = slash_to_yen(pnam);
			if(!name.IsEmpty()) name = IncludeTrailingPathDelimiter(name);
			name += slash_to_yen(fnam);
			while(StartsStr(L"\\", name)) name.Delete(1, 1);
			name = ExcludeTrailingPathDelimiter(name);

			//展開先の外を指す名前は扱わない
			UnicodeString chk = L"\\" + name + L"\\";
			if(name.IsEmpty() || ContainsStr(name, L":") || ContainsStr(chk, L"\\..\\")) continue;

			item.name = name;
			items.push_back(item);
		}
		return true;
	}
	catch(...) {
		return false;
	}
}

//---------------------------------------------------------------------------
//dnam 以下のファイルとディレクトリを取得 (UserArcUnit::GetItemList と同じ形)
//---------------------------------------------------------------------------
void SpiUnit::GetItemList(
	UnicodeString arc_file,	//書庫ファイル名
	UnicodeString dnam,		//対象ディレクトリ名
	TStrings *f_lst,		//[o] ファイル名リスト
	TStrings *d_lst)		//[o] ディレクトリ名リスト
{
	std::vector<spi_item> items;
	if(!GetItems(arc_file, items)) return;

	UnicodeString top = IncludeTrailingPathDelimiter(dnam);
	//空のディレクトリもコピー先に作られるように、自身も含める
	if(d_lst && d_lst->IndexOf(dnam)==-1) d_lst->Add(dnam);

	for(const spi_item &item : items) {
		if(!StartsText(top, item.name)) continue;
		if(item.is_dir) {
			if(d_lst && d_lst->IndexOf(item.name)==-1) d_lst->Add(item.name);
		}
		else if(f_lst) f_lst->Add(item.name);
	}
}

//---------------------------------------------------------------------------
//1 項目をメモリに展開
//---------------------------------------------------------------------------
bool SpiUnit::ExtractItem(spi_info *sp, UnicodeString arc_file, const spi_item &item, TMemoryStream *ms)
{
	HANDLE hMem = NULL;
	int ret = sp->GetFileW?
		(*sp->GetFileW)(arc_file.c_str(), item.position, (LPWSTR)&hMem, 0x100, NULL, 0) :
		(*sp->GetFile)(AnsiString(arc_file).c_str(), item.position, (LPSTR)&hMem, 0x100, NULL, 0);
	if(ret!=0) return false;

	if(hMem) {
		SCOPE_EXIT(
		::LocalFree(hMem);
		);
		void *bp = ::LocalLock(hMem);
		SIZE_T sz = ::LocalSize(hMem);
		if(ms && bp && sz>0) {
			ms->WriteBuffer(bp, (int)sz);
			ms->Seek((__int64)0, soFromBeginning);
		}
		::LocalUnlock(hMem);
	}
	return true;
}

//---------------------------------------------------------------------------
//1 項目をファイルに展開し、書庫内の更新日時を設定
//---------------------------------------------------------------------------
bool SpiUnit::ExtractToFile(spi_info *sp, UnicodeString arc_file, const spi_item &item, UnicodeString dst_nam)
{
	std::unique_ptr<TMemoryStream> ms(new TMemoryStream());
	if(!ExtractItem(sp, arc_file, item, ms.get())) return false;
	ms->SaveToFile(dst_nam);

	if(item.time!=0) {
		struct tm *f_t = localtime(&item.time);
		if(f_t) set_file_age(dst_nam, TDateTime(f_t->tm_year + 1900, f_t->tm_mon + 1, f_t->tm_mday,
												f_t->tm_hour, f_t->tm_min, f_t->tm_sec, 0));
	}
	return true;
}

//---------------------------------------------------------------------------
//一覧から名前の一致する項目を探す (大文字小文字まで一致するものを優先)
//---------------------------------------------------------------------------
static const spi_item* find_item(const std::vector<spi_item> &items, UnicodeString fnam)
{
	const spi_item *ret = NULL;
	for(const spi_item &item : items) {
		if(item.is_dir) continue;
		if(SameStr(fnam, item.name)) return &item;
		if(!ret && SameText(fnam, item.name)) ret = &item;
	}
	return ret;
}

//---------------------------------------------------------------------------
//書庫内のファイルを取得
//---------------------------------------------------------------------------
bool SpiUnit::UnPack(UnicodeString arc_file, UnicodeString fnam, TMemoryStream *ms)
{
	try {
		spi_info *sp = FindPlugin(arc_file, true);	if (!sp) Abort();
		std::vector<spi_item> items;
		if(!GetItems(arc_file, items)) Abort();
		const spi_item *item = find_item(items, fnam);
		return item && ExtractItem(sp, arc_file, *item, ms);
	}
	catch(...) {
		return false;
	}
}
//---------------------------------------------------------------------------
//指定のファイル (または @一覧) を dst_dir の直下に展開する (閲覧用)
//---------------------------------------------------------------------------
bool SpiUnit::UnPack(UnicodeString arc_file, UnicodeString fnam, UnicodeString dst_dir)
{
	try {
		std::unique_ptr<TStringList> f_lst(new TStringList());
		if (remove_top_AT(fnam)) {
			f_lst->LoadFromFile(fnam);
			for (int i=0; i<f_lst->Count; i++)
				f_lst->Strings[i] = exclude_quot(f_lst->Strings[i]);
		}
		else {
			f_lst->Add(fnam);
		}

		spi_info *sp = FindPlugin(arc_file, true);	if (!sp) Abort();
		std::vector<spi_item> items;
		if(!GetItems(arc_file, items)) Abort();
		for(int i=0; i<f_lst->Count; i++) {
			const spi_item *item = find_item(items, f_lst->Strings[i]);
			if(!item) Abort();
			UnicodeString dst_nam = IncludeTrailingPathDelimiter(dst_dir) + ExtractFileName(item->name);
			if(!ExtractToFile(sp, arc_file, *item, dst_nam)) Abort();
		}

		ErrMsg = EmptyStr;
		return true;
	}
	catch(...) {
		ErrMsg = L"展開に失敗しました";
		return false;
	}
}
//---------------------------------------------------------------------------
//一覧のファイルを 1 件ずつ、書庫内の相対パスを保って展開する (コピー用)
//---------------------------------------------------------------------------
bool SpiUnit::UnPack(UnicodeString arc_file, TStrings *f_lst, UnicodeString dst_dir)
{
	try {
		spi_info *sp = FindPlugin(arc_file, true);	if (!sp) Abort();
		std::vector<spi_item> items;
		if(!GetItems(arc_file, items)) Abort();
		for (int i=0; i<f_lst->Count; i++) {
			const spi_item *item = find_item(items, f_lst->Strings[i]);
			if(!item) Abort();
			UnicodeString dst_nam = IncludeTrailingPathDelimiter(dst_dir) + item->name;
			UnicodeString dst_path = ExtractFilePath(dst_nam);
			if(!dir_exists(dst_path) && !create_ForceDirs(dst_path)) Abort();
			if(!ExtractToFile(sp, arc_file, *item, dst_nam)) Abort();
		}

		ErrMsg = EmptyStr;
		return true;
	}
	catch(...) {
		ErrMsg = L"展開に失敗しました";
		return false;
	}
}

//---------------------------------------------------------------------------
//構造体レイアウト検証用
//	書庫の先頭数件を文字列化して返す。項目名やサイズが化けている場合は
//	spiunit.h の SPH_FILEINFO_64BIT を切り替えて再確認すること。
//---------------------------------------------------------------------------
UnicodeString SpiUnit::DumpArchiveInfo(UnicodeString arc_file, int max_entry)
{
	UnicodeString ret;
	try {
		spi_info *sp = FindPlugin(arc_file, true);
		if (!sp) return "plugin not found";

		ret.cat_sprintf(L"plugin  : %s\r\n", sp->FileName.c_str());
		ret.cat_sprintf(L"type    : %s\r\n", sp->VerType.c_str());
		ret.cat_sprintf(L"fileInfoW size = %d\r\n", (int)sizeof(fileInfoW));

		HLOCAL lphInfo = NULL;
		if (!sp->GetArchiveInfoW) return ret + "GetArchiveInfoW not available";
		if ((*sp->GetArchiveInfoW)(arc_file.c_str(), 0, 0, &lphInfo)!=0 || !lphInfo)
			return ret + "GetArchiveInfoW failed";

		fileInfoW *pinfW = reinterpret_cast<fileInfoW *>(lphInfo);
		for (int i=0; i<max_entry; i++) {
			fileInfoW *ip = &pinfW[i];
			if (ip->method[0]=='\0') break;
			ret.cat_sprintf(L"[%d] name=\"%s\" path=\"%s\" size=%I64u pos=%I64u\r\n",
				i, ip->filename, ip->path,
				(unsigned __int64)ip->filesize, (unsigned __int64)ip->position);
		}
		::LocalFree(lphInfo);
	}
	catch(...) {
		ret += "exception";
	}
	return ret;
}
//---------------------------------------------------------------------------
