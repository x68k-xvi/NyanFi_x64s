//----------------------------------------------------------------------//
// MP3 ID3タグ情報の処理												//
//																		//
//----------------------------------------------------------------------//
#include "usr_str.h"
#include "usr_wic.h"
#include "usr_file_ex.h"
#include "usr_shell.h"
#include "usr_id3.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
namespace {

/** @brief ID3ヘッダ */
struct id3_hdr {
	char hdr_id[3];
	BYTE maj_ver;
	BYTE revision;
	BYTE flag;
	BYTE size[4];
};

/** @brief フレームヘッダ(v2.3,v2.4) */
struct id3_frm_hdr {
	char frame_id[4];
	BYTE size[4];
	BYTE flag[2];
};

/** @brief フレームヘッダ(v2.2) */
struct id3_frm_hdr_2 {
	char frame_id[3];
	BYTE size[3];
};

//---------------------------------------------------------------------------
unsigned int get_SynchsafeInt(const BYTE *p)
{
	return (unsigned int)(((p[0]&0x7f) << 21) + ((p[1]&0x7f) << 14) + ((p[2]&0x7f) << 7) + (p[3] & 0x7f));
}
//---------------------------------------------------------------------------
unsigned int get_32bitInt(const BYTE *p)
{
	return ((unsigned int)p[0] << 24) | ((unsigned int)p[1] << 16) |
		   ((unsigned int)p[2] << 8) | (unsigned int)p[3];
}
//---------------------------------------------------------------------------
unsigned int get_24bitInt(const BYTE *p)
{
	return (unsigned int)((p[0] << 16) + (p[1] << 8) + p[2]);
}

//---------------------------------------------------------------------------
UnicodeString get_str_from_buf(const char *c, int size)
{
	std::unique_ptr<char[]> ts(new char[size + 1]);
	char *p = ts.get();
	::CopyMemory(p, c, size);
	p += size;
	*p = '\0';
	return UnicodeString(ts.get());
}

//---------------------------------------------------------------------------
//バージョンを取得し、先頭フレームヘッダへ
//  戻り値: ID3v2ヘッダを認識できた場合 true
//---------------------------------------------------------------------------
bool ID3_getVer_toFrame(TFileStream *fs, __int64 *last, unsigned int *majv)
{
	try {
		if (!fs || !last || !majv || fs->Size < 10) Abort();
		id3_hdr idhdr;
		fs->ReadBuffer(&idhdr, 10);
		if (idhdr.hdr_id[0]!='I' || idhdr.hdr_id[1]!='D' || idhdr.hdr_id[2]!='3') Abort();
		for (int i=0; i<4; i++) if (idhdr.size[i] & 0x80) Abort();
		unsigned int size = get_SynchsafeInt(&idhdr.size[0]);
		*last = (__int64)size + 10;
		if (*last > fs->Size) Abort();
		*majv = idhdr.maj_ver;
		if (idhdr.maj_ver!=2 && idhdr.maj_ver!=3 && idhdr.maj_ver!=4) Abort();
		if (idhdr.maj_ver>=3 && (idhdr.flag & 0x40)) {
			//拡張ヘッダがあれば読み飛ばす
			BYTE exsz[4];
			if (*last - fs->Position < 4) Abort();
			fs->ReadBuffer(&exsz[0], 4);
			if (idhdr.maj_ver==4) {
				for (int i=0; i<4; i++) if (exsz[i] & 0x80) Abort();
			}
			__int64 ex_size = (idhdr.maj_ver==4)? get_SynchsafeInt(&exsz[0]) : get_32bitInt(&exsz[0]);
			if (idhdr.maj_ver==4) {
				if (ex_size < 4) Abort();
				ex_size -= 4;
			}
			if (ex_size > *last - fs->Position) Abort();
			fs->Seek(ex_size, soFromCurrent);
		}
		return true;
	}
	catch (...) {
		return false;
	}
}

} // namespace

//---------------------------------------------------------------------------
//MP3ファイルの ID3 Tag v2/v1 情報を取得
//---------------------------------------------------------------------------
bool ID3_GetInf(
	UnicodeString fnam,		//ファイル名
	TStringList *lst,		//結果リスト(項目=内容 の形式で格納)
	bool id_min)			//最小限の情報を T??=の形式で取得
{
	bool ret = false;
	if (!lst) return false;
	try {
		if (!file_exists(fnam)) Abort();
		auto fs = std::make_unique<TFileStream>(cv_ex_filename(fnam), fmOpenRead | fmShareDenyNone);
		unsigned int maj_ver = 0;
		__int64 last_p = 0;
		if (ID3_getVer_toFrame(fs.get(), &last_p, &maj_ver)) {
			//ID3v2
			lst->Add(get_PropTitle(L"ID3バージョン").cat_sprintf(L"2.%u", maj_ver));

			//フレームヘッダ
			for (;;) {
				const int hdr_size = (maj_ver==2)? 6 : 10;
				if (fs->Position==last_p) break;
				if (fs->Position > last_p) Abort();
				if (last_p - fs->Position < hdr_size) break;
				id3_frm_hdr   frmhdr;
				id3_frm_hdr_2 frmhdr2;
				UnicodeString id_str;
				if (maj_ver==2) {
					fs->ReadBuffer(&frmhdr2, 6);
					id_str = get_str_from_buf(frmhdr2.frame_id, 3);
				}
				else {
					fs->ReadBuffer(&frmhdr, 10);
					id_str = get_str_from_buf(frmhdr.frame_id, 4);
				}
				if (id_str.IsEmpty()) break;

				unsigned int size = 0;
				switch (maj_ver) {
				case 2: size = get_24bitInt(&frmhdr2.size[0]);		break;
				case 3: size = get_32bitInt(&frmhdr.size[0]);		break;
				case 4:
					for (int i=0; i<4; i++) if (frmhdr.size[i] & 0x80) Abort();
					size = get_SynchsafeInt(&frmhdr.size[0]);
					break;
				}
				if ((__int64)size > last_p - fs->Position) Abort();
				if (maj_ver>=3 && frmhdr.flag[1]!=0) {
					fs->Seek((__int64)size, soFromCurrent);
					continue;
				}

				if (id_str[1]==L'T')  {
					if (size==0) continue;
					//テキストエンコーディング
					BYTE code = fsRead_byte(fs.get());
					size--;
					//表示名に変換
					UnicodeString lbuf = id_str;
					if (id_min) {
						if		(contained_wd_i(L"TPE1|TP1", id_str)) lbuf = L"TP1=";
						else if (contained_wd_i(L"TALB|TAL", id_str)) lbuf = L"TAL=";
						else if (contained_wd_i(L"TIT2|TT2", id_str)) lbuf = L"TT2=";
						else if (contained_wd_i(L"TRCK|TRK", id_str)) lbuf = L"TRK=";
						else if (contained_wd_i(L"TYER|TYE", id_str)) lbuf = L"TYE=";
						else										     lbuf = EmptyStr;
					}
					else {
						if		(contained_wd_i(L"TALB|TAL", id_str)) lbuf = L"アルバム名";
						else if (contained_wd_i(L"TCOM|TCM", id_str)) lbuf = L"作曲者";
						else if (contained_wd_i(L"TCON|TCO", id_str)) lbuf = L"ジャンル";
						else if (contained_wd_i(L"TCOP|TCR", id_str)) lbuf = L"著作権情報";
						else if (contained_wd_i(L"TDAT|TDA", id_str)) lbuf = L"日付";
						else if (contained_wd_i(L"TENC|TEN", id_str)) lbuf = L"エンコード";
						else if (contained_wd_i(L"TIT1|TT1", id_str)) lbuf = L"グループ";
						else if (contained_wd_i(L"TIT2|TT2", id_str)) lbuf = L"タイトル";
						else if (contained_wd_i(L"TIT3|TT3", id_str)) lbuf = L"サブタイトル";
						else if (contained_wd_i(L"TLEN|TLE", id_str)) lbuf = L"曲の長さ";
						else if (contained_wd_i(L"TORY|TOR|TDOR", id_str)) lbuf = L"原曲リリース年";
						else if (contained_wd_i(L"TPE1|TP1", id_str)) lbuf = L"アーティスト";
						else if (contained_wd_i(L"TPE2|TP2", id_str)) lbuf = L"バンド/伴奏";
						else if (contained_wd_i(L"TPE3|TP3", id_str)) lbuf = L"指揮者";
						else if (contained_wd_i(L"TPOS|TPA", id_str)) lbuf = L"ディスク＃";
						else if (contained_wd_i(L"TPUB|TPB", id_str)) lbuf = L"出版社";
						else if (contained_wd_i(L"TRCK|TRK", id_str)) lbuf = L"トラック＃";
						else if (contained_wd_i(L"TRDA|TRD|TDRC", id_str)) lbuf = L"録音日時";
						else if (contained_wd_i(L"TYER|TYE", id_str)) lbuf = L"リリース年";
						else										  lbuf = id_str;
						lbuf = get_PropTitle(lbuf);
					}

					//文字列
					auto ms = std::make_unique<TMemoryStream>();
					if (ms->CopyFrom(fs.get(), size)!=(__int64)size) Abort();
					ms->Seek(0, soFromBeginning);
					auto ts = std::make_unique<TStringList>();
					switch (code) {
					case 3:	 ts->LoadFromStream(ms.get(), TEncoding::UTF8); break;
					default: ts->LoadFromStream(ms.get());
					}
					if (ts->Count>0 && !lbuf.IsEmpty()) lst->Add(lbuf + Trim(ts->Strings[0]));
				}
				else {
					fs->Seek((__int64)size, soFromCurrent);
				}
				if (fs->Position>=last_p) break;
			}

			ret = true;
		}
		else {
			//ID3v1
			if (fs->Size<128) Abort();
			char fbuf[128];
			fs->Seek(-128, soFromEnd);
			fs->ReadBuffer(fbuf, 128);
			std::unique_ptr<char[]> sbuf(new char[32]);
			char *sp = sbuf.get();
			UnicodeString tmp;
			char *s = &fbuf[0]; memcpy(sp, s, 3); sp[ 3] = '\0'; tmp = sp;
			if (SameText(tmp, L"TAG")) {
				add_PropLine(L"ID3バージョン", L"1", lst);
				s = &fbuf[ 3]; memcpy(sp, s, 30); sp[30] = '\0'; tmp = sp;
				lst->Add((id_min? UnicodeString(L"TT2=") : get_PropTitle(L"トラック名")) + tmp);
				s = &fbuf[33]; memcpy(sp, s, 30); sp[30] = '\0'; tmp = sp;
				lst->Add((id_min? UnicodeString(L"TP1=") : get_PropTitle(L"アーティスト名")) + tmp);
				s = &fbuf[63]; memcpy(sp, s, 30); sp[30] = '\0'; tmp = sp;
				lst->Add((id_min? UnicodeString(L"TAL=") : get_PropTitle(L"アルバム名")) + tmp);
				s = &fbuf[93]; memcpy(sp, s,  4); sp[ 4] = '\0'; tmp = sp;
				lst->Add((id_min? UnicodeString(L"TYE=") : get_PropTitle(L"リリース年")) + tmp);
				s = &fbuf[97]; memcpy(sp, s, 30); sp[30] = '\0'; tmp = sp;
				if (!id_min) add_PropLine(L"コメント", tmp, lst);
				ret = true;
			}
		}
	}
	catch (...) {
		lst->Clear();
	}
	return ret;
}

//---------------------------------------------------------------------------
//MP3ファイルから埋め込み画像をビットマップで取得 or ファイルに出力
//---------------------------------------------------------------------------
bool ID3_GetImage(
	UnicodeString fnam,			//ファイル名
	Graphics::TBitmap *bmpimg,	//出力ビットマップ (default = NULL)
	UnicodeString o_fnam)		//出力ファイル名	 (default = EmptyStr)
{
	bool ok = false;
	try {
		if (!file_exists(fnam)) Abort();
		auto fs = std::make_unique<TFileStream>(cv_ex_filename(fnam), fmOpenRead | fmShareDenyNone);

		//ID3v2タグヘッダ
		unsigned int maj_ver = 0;
		__int64 last_p = 0;
		if (!ID3_getVer_toFrame(fs.get(), &last_p, &maj_ver)) Abort();

		//フレームヘッダ
		for (;;) {
			const int hdr_size = (maj_ver==2)? 6 : 10;
			if (fs->Position==last_p) break;
			if (fs->Position > last_p) Abort();
			if (last_p - fs->Position < hdr_size) break;
			id3_frm_hdr   frmhdr;
			id3_frm_hdr_2 frmhdr2;
			UnicodeString id_str;
			if (maj_ver==2) {
				fs->ReadBuffer(&frmhdr2, 6);
				id_str = get_str_from_buf(frmhdr2.frame_id, 3);
			}
			else {
				fs->ReadBuffer(&frmhdr, 10);
				id_str = get_str_from_buf(frmhdr.frame_id, 4);
			}
			if (id_str.IsEmpty()) break;

			unsigned int size = 0;
			switch (maj_ver) {
			case 2: size = get_24bitInt(&frmhdr2.size[0]);		break;
			case 3: size = get_32bitInt(&frmhdr.size[0]);		break;
			case 4:
				for (int i=0; i<4; i++) if (frmhdr.size[i] & 0x80) Abort();
				size = get_SynchsafeInt(&frmhdr.size[0]);
				break;
			}
			if ((__int64)size > last_p - fs->Position) Abort();
			if (maj_ver>=3 && frmhdr.flag[1]!=0) {
				fs->Seek((__int64)size, soFromCurrent);
				continue;
			}

			if (contained_wd_i(L"APIC|PIC", id_str)) {
				if (size==0) Abort();
				//テキストエンコーディング
				BYTE code = fsRead_byte(fs.get());
				size--;
				bool is_16 = (code==1 || code==2);

				std::unique_ptr<char[]> tbuf(new char[32]());
				//画像形式
				if (maj_ver==2) {
					if (size < 3) Abort();
					fs->ReadBuffer(tbuf.get(), 3);
					tbuf[3] = '\0';
					size -= 3;
				}
				//MIMEタイプ
				else {
					char *pb = tbuf.get();
					bool terminated = false;
					for (int i=0; i<31 && size>0; i++,pb++) {
						fs->ReadBuffer(pb, 1);
						size--;
						if (*pb=='\0') {
							terminated = true;
							break;
						}
					}
					if (!terminated) Abort();
				}
				UnicodeString img_typ = tbuf.get();

				//画像タイプ
				if (size==0) Abort();
				fs->Seek(1, soFromCurrent);
				size--;
				//Description は読み飛ばす
				int nul_cnt = 0;
				for (;;) {
					if (size==0) Abort();
					char d = fsRead_byte(fs.get());
					size--;
					if (d=='\0') nul_cnt++;
					else nul_cnt = 0;
					if (!is_16 && nul_cnt==1) break;
					if ( is_16 && nul_cnt==2) break;
				}
				//イメージ
				auto ms = std::make_unique<TMemoryStream>();
				if (ms->CopyFrom(fs.get(), size)!=(__int64)size) Abort();
				ms->Seek(0, soFromBeginning);

				if (contained_wd_i(L"image/jpeg|jpg", img_typ)) {
					if (bmpimg) {
						if (!WIC_get_from_memory(ms.get(), bmpimg, GUID_ContainerFormatJpeg)) Abort();
						ok = !bmpimg->Empty;
					}
					else if (!o_fnam.IsEmpty()) {
						o_fnam = ChangeFileExt(o_fnam, L".jpg");
						ms->SaveToFile(cv_ex_filename(o_fnam));
						ok = true;
					}
				}

				else if (contained_wd_i(L"image/png|png", img_typ)) {
					if (bmpimg) {
						if (!WIC_get_from_memory(ms.get(), bmpimg, GUID_ContainerFormatPng)) Abort();
						ok = !bmpimg->Empty;
					}
					else if (!o_fnam.IsEmpty()) {
						o_fnam = ChangeFileExt(o_fnam, L".png");
						ms->SaveToFile(cv_ex_filename(o_fnam));
						ok = true;
					}
				}
				if (ok) break;
			}
			else {
				fs->Seek((__int64)size, soFromCurrent);
			}
			if (fs->Position>=last_p) break;
		}
	}
	catch (...) {
		ok = false;
	}

	return ok;
}
//---------------------------------------------------------------------------
