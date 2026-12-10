//----------------------------------------------------------------------//
// Exif 情報の処理														//
//																		//
//----------------------------------------------------------------------//
#include <time.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include "usr_str.h"
#include "usr_file_ex.h"
#include "usr_exif.h"

namespace {

constexpr std::uint32_t MAX_EXIF_VALUE_COUNT = 1024U * 1024U;

bool stream_range_is_valid(TStream *stream, __int64 offset, unsigned __int64 size)
{
	if (!stream || offset<0) return false;
	unsigned __int64 stream_size = static_cast<unsigned __int64>(stream->Size);
	unsigned __int64 start = static_cast<unsigned __int64>(offset);
	return start<=stream_size && size<=stream_size - start;
}

__int64 checked_tiff_offset(TFileStream *fs, int top, std::uint32_t offset,
	unsigned __int64 size)
{
	if (top<0) Abort();
	unsigned __int64 absolute = static_cast<unsigned __int64>(top) + offset;
	if (absolute>static_cast<unsigned __int64>(std::numeric_limits<__int64>::max())
		|| !stream_range_is_valid(fs, static_cast<__int64>(absolute), size))
		Abort();
	return static_cast<__int64>(absolute);
}

std::uint32_t read_uint32(const unsigned char *buf, bool big_endian)
{
	if (big_endian) {
		return (static_cast<std::uint32_t>(buf[0]) << 24)
			| (static_cast<std::uint32_t>(buf[1]) << 16)
			| (static_cast<std::uint32_t>(buf[2]) << 8)
			| static_cast<std::uint32_t>(buf[3]);
	}
	return static_cast<std::uint32_t>(buf[0])
		| (static_cast<std::uint32_t>(buf[1]) << 8)
		| (static_cast<std::uint32_t>(buf[2]) << 16)
		| (static_cast<std::uint32_t>(buf[3]) << 24);
}

}

//---------------------------------------------------------------------------
float CIFF_ev(int v)
{
	if (v==std::numeric_limits<int>::min()) return 0.0f;

	float sig = (v<0)? -1.0 : 1.0;
	if (v<0) v = -v;

	float fr = v & 0x1f;
	v -= fr;
	if		(fr==0x0c) fr = 0x20/3.0;
	else if (fr==0x14) fr = 0x40/3.0;
	return sig * (v + fr)/0x20;
}

//---------------------------------------------------------------------------
//！エラー時に EReadError 例外送出
//---------------------------------------------------------------------------
void CIFF_parse(TFileStream *fs, TStringList *lst, int ofs, int length, bool bsw,
	int depth = 0)
{
	if (!fs || !lst || depth>32 || ofs<0 || length<4
		|| length>std::numeric_limits<int>::max() - ofs
		|| !stream_range_is_valid(fs, ofs, static_cast<unsigned int>(length)))
		Abort();

	UnicodeString itmbuf;

	fs->Seek(ofs + length - 4, soFromBeginning);
	std::uint32_t table_offset = static_cast<std::uint32_t>(fsRead_int4(fs, bsw));
	if (table_offset>static_cast<std::uint32_t>(length - 2)) Abort();
	int tb_ofs = ofs + static_cast<int>(table_offset);
	fs->Seek(tb_ofs, soFromBeginning);
	int recn = fsRead_int2(fs, bsw);
	if (recn<0 || static_cast<unsigned __int64>(recn)>
		(static_cast<unsigned __int64>(ofs + length - tb_ofs - 2)/10))
		Abort();
	for (int i=0; i<recn; i++) {
		int tag  = fsRead_int2(fs, bsw);
		std::uint32_t len = static_cast<std::uint32_t>(fsRead_int4(fs, bsw));
		std::uint32_t relative_offset = static_cast<std::uint32_t>(fsRead_int4(fs, bsw));
		bool in_dir = (tag & 0x4000);
		int aoff = 0;
		if (!in_dir) {
			__int64 absolute_offset = static_cast<__int64>(ofs) + relative_offset;
			if (absolute_offset>std::numeric_limits<int>::max()
				|| !stream_range_is_valid(fs, absolute_offset, len))
				Abort();
			aoff = static_cast<int>(absolute_offset);
		}

		int p = fs->Seek(0, soFromCurrent);
		if (((tag >> 8)==0x28 || (tag >> 8)==0x30) && !in_dir) {
			//Subdirectory
			if (len>static_cast<std::uint32_t>(std::numeric_limits<int>::max())) Abort();
			CIFF_parse(fs, lst, aoff, static_cast<int>(len), bsw, depth + 1);
		}
		else {
			int tagID = tag & 0x3fff;
			if (in_dir) {
				fs->Seek(tb_ofs + i*10 + 4, soFromBeginning);
				//FocalLength
				if (tagID==0x1029) {
					fs->Seek(2, soFromCurrent);
					lst->Add(itmbuf.sprintf(L"37386=%umm", fsRead_int2(fs, bsw)));
				}
			}
			else {
				fs->Seek(aoff, soFromBeginning);
				//Camera Name
				if (tagID==0x080a) {
					if (len>static_cast<std::uint32_t>(std::numeric_limits<int>::max() - 2)) Abort();
					auto buf = std::make_unique<BYTE[]>(static_cast<size_t>(len) + 2);
					if (fs->Read(buf.get(), static_cast<int>(len))==static_cast<int>(len)) {
						UnicodeString s;
						std::uint32_t cp = 0;
						while (cp<len && buf[cp]!='\0') s.cat_sprintf(L"%c", buf[cp++]);
						lst->Add(L"271=" + s);
						cp++; s = EmptyStr;
						while (cp<len && buf[cp]!='\0') s.cat_sprintf(L"%c", buf[cp++]);
						lst->Add(L"272=" + s);
					}
				}
				//ImageSpec
				else if (tagID==0x1810) {
					if (len<16) Abort();
					//サイズ
					lst->Add(itmbuf.sprintf(L"256=%u", fsRead_int4(fs, bsw)));
					lst->Add(itmbuf.sprintf(L"257=%u", fsRead_int4(fs, bsw)));
					fs->Seek(4, soFromCurrent);
					//方向
					int a = fsRead_int4(fs, bsw);
					a = (a==90)? 6 : (a==180)? 3 : (a==270)? 8 : 1;
					lst->Add(itmbuf.sprintf(L"274=%u", a));
				}
				//CapturedTime
				else if (tagID==0x180e) {
					if (len<4) Abort();
					TDateTime dt = fsRead_int4(fs, bsw)/(24.0 * 60 * 60);
					dt += (TDateTime(1970, 1, 1) - TDateTime(0));
					lst->Add(L"36867=" + FormatDateTime(L"yyyy'/'mm'/'dd hh:nn:ss", dt));
				}
				//ShotInfo
				else if (tagID==0x102a) {
					if (len<16) Abort();
					//index=1..
					fs->Seek(aoff + 1*2, soFromBeginning);
					int a_iso = fsRead_int2(fs, bsw);
					int b_iso = fsRead_int2(fs, bsw);
					double a_iso_value = exp(a_iso/32.0*log(2.0))*100.0;
					double b_iso_value = exp(b_iso/32.0*log(2.0))*100/32.0 + 0.5;
					a_iso = (std::isfinite(a_iso_value)
						&& a_iso_value<=std::numeric_limits<int>::max())?
						static_cast<int>(a_iso_value) : 0;
					b_iso = (std::isfinite(b_iso_value)
						&& b_iso_value<=std::numeric_limits<int>::max())?
						static_cast<int>(b_iso_value) : 0;
					lst->Add(itmbuf.sprintf(L"AutoISO=%u", a_iso));
					lst->Add(itmbuf.sprintf(L"BaseISO=%u", b_iso));
					//index=4..
					fs->Seek(aoff + 4*2, soFromBeginning);
					int f  = fsRead_int2(fs, bsw);
					int s  = fsRead_int2(fs, bsw);
					int e  = (short)fsRead_int2(fs, bsw);
					int wb = fsRead_int2(fs, bsw);
					// 4:F
					float ff = exp(CIFF_ev(f)*log(2.0)/2);
					lst->Add(itmbuf.sprintf(L"33437=%.1f", ff));
					// 5:ET
					float ss = exp(-CIFF_ev(s)*log(2.0));
					if (ss>0 && ss<0.25001) {
						double reciprocal = 0.5 + 1.0/ss;
						if (reciprocal<=std::numeric_limits<int>::max()) {
							int r = static_cast<int>(reciprocal);
							if (r>50) r -= (r%10);
							lst->Add(itmbuf.sprintf(L"33434=1/%u", r));
						}
					}
					else {
						lst->Add(itmbuf.sprintf(L"33434=%.1f", ss));
					}
					// 6:EV
					float ev = CIFF_ev(e);
					lst->Add(itmbuf.sprintf(L"37380=%s%.1f", (ev>0)? L"+" : null_TCHAR, ev));
					// 7:WB
					lst->Add(itmbuf.sprintf(L"CN:4.7=%u", wb));
				}
				//CameraSettings
				else if (tagID==0x102d) {
					if (len<52) Abort();
					//Index=16 ISO
					fs->Seek(aoff + 16*2, soFromBeginning);
					int v = fsRead_int2(fs, bsw);
					UnicodeString vstr;
					if (v!=0x7fff) {
						if (v & 0x4000) {
						    vstr = v & 0x3fff;
						}
						else {
							switch (v) {
							//case  0: vstr = "n/a";       break;
							//case 14: vstr = "Auto High"; break;
							//case 15: vstr = "Auto";      break;
							case 16: vstr = L"50";  break;
							case 17: vstr = L"100"; break;
							case 18: vstr = L"200"; break;
							case 19: vstr = L"400"; break;
							case 20: vstr = L"800"; break;
							}
						}
					}
					if (!vstr.IsEmpty()) lst->Add(L"CameraISO=" + vstr);
					//Index=23 レンズ
					fs->Seek(aoff + 23*2, soFromBeginning);
					lst->Add(itmbuf.sprintf(L"CN:1.23=%u", fsRead_int2(fs, bsw)));
					lst->Add(itmbuf.sprintf(L"CN:1.24=%u", fsRead_int2(fs, bsw)));
					lst->Add(itmbuf.sprintf(L"CN:1.25=%u", fsRead_int2(fs, bsw)));
				}
			}
		}
		fs->Seek(p, soFromBeginning);
	}
}

//---------------------------------------------------------------------------
// 指定ファイルの CIFF 情報を取得して Exif 一覧に変換
//---------------------------------------------------------------------------
bool CIFF_GetInf(
	UnicodeString fnam,		//ファイル名
	TStringList *lst)		//結果格納リスト
{
	if (!lst) return false;
	lst->Clear();
	if (fnam.IsEmpty()) return false;
	if (!file_exists(fnam)) return false;

	bool ok;
	try {
		auto fs = std::make_unique<TFileStream>(cv_ex_filename(fnam), fmOpenRead | fmShareDenyNone);
		if (fs->Size>std::numeric_limits<int>::max()) Abort();
		unsigned char xbuf[16];
		bool BigEndian;
		fs->ReadBuffer(xbuf, 2);
		if 		(xbuf[0]==0x4d && xbuf[1]==0x4d) BigEndian = true;
		else if (xbuf[0]==0x49 && xbuf[1]==0x49) BigEndian = false;
		else Abort();
		int hlen = fsRead_int4(fs.get(), BigEndian);
		if (hlen<0 || hlen>fs->Size) Abort();

		if (!fsRead_check_char(fs.get(), "HEAPCCDR")) Abort();

		int p = fs->Seek(0, soFromEnd);
		CIFF_parse(fs.get(), lst, hlen, p - hlen, BigEndian);

		//ISO
		int iso   = get_ListIntVal(lst, L"CameraISO");
		int a_iso = get_ListIntVal(lst, L"AutoISO");
		int b_iso = get_ListIntVal(lst, L"BaseISO");
		if (iso==0 && a_iso>0 && b_iso>0) {
			__int64 calculated_iso = static_cast<__int64>(b_iso) * a_iso / 100;
			if (calculated_iso<=std::numeric_limits<int>::max())
				iso = static_cast<int>(calculated_iso);
		}
		if (iso==0) iso = b_iso;
		if (iso>0) lst->Add(UnicodeString().sprintf(L"34855=%u", iso));

		ok = true;
	}
	catch (...) {
		lst->Clear();
		ok = false;
	}
	return ok;
}

//---------------------------------------------------------------------------
//IFDから情報を取得
//！エラー時に EReadError 例外送出
//---------------------------------------------------------------------------
void EXIF_get_idf_inf(
	TFileStream *fs,
	int  top,
	bool bsw,			//BigEndian か？
	TStringList *lst,	//結果格納リスト
	UnicodeString id)	//追加ID	(default=EmptyStr)
{
	if (!fs || !lst || top<0 || !stream_range_is_valid(fs, fs->Position, 2)) Abort();

	unsigned char vbuf[8] = {};
	UnicodeString tmp;

	unsigned short entn = fsRead_int2(fs, bsw);
	if (!stream_range_is_valid(fs, fs->Position,
		static_cast<unsigned __int64>(entn) * 12)) Abort();
	for (unsigned short i=0; i<entn; i++) {
		std::memset(vbuf, 0, sizeof(vbuf));
		int tag   = fsRead_int2(fs, bsw);	//タグ
		int dtype = fsRead_int2(fs, bsw);	//値のタイプ
		std::uint32_t count = static_cast<std::uint32_t>(fsRead_int4(fs, bsw));	//値の数
		if (count>MAX_EXIF_VALUE_COUNT) Abort();
		fs->ReadBuffer(vbuf, 4);			//値または値へのオフセット

		unsigned short v_s0 = bsw ? (unsigned short)((vbuf[0] << 8)|vbuf[1])
								  : (unsigned short)((vbuf[1] << 8)|vbuf[0]);
		unsigned short v_s1 = bsw ? (unsigned short)((vbuf[2] << 8)|vbuf[3])
								  : (unsigned short)((vbuf[3] << 8)|vbuf[2]);

		std::uint32_t v_ui = read_uint32(vbuf, bsw);
		std::int32_t v_si = static_cast<std::int32_t>(v_ui);

		UnicodeString val_str;
		__int64 p;

		if (tag==37500) {	//メーカーノート
			val_str = v_ui;
		}
		else {
			switch (dtype) {
			case  1:	//BYTE
				for (int i=0; i<count && i<4; i++) {
					if (i>0) val_str += L",";
					val_str.cat_sprintf(L"%u", vbuf[i]);
				}
				break;
			case  3:	//SHORT
				if (count>2) {
					p = fs->Position;
					fs->Seek(checked_tiff_offset(fs, top, v_ui,
						static_cast<unsigned __int64>(count) * 2), soFromBeginning);
					for (std::uint32_t i=0; i<count; i++) {
						if (i>0) val_str += L",";
						val_str.cat_sprintf(L"%u", fsRead_int2(fs, bsw));
					}
					fs->Seek(p, soFromBeginning);
				}
				else if (count>0) {
					val_str = v_s0;
					if (count==2) val_str.cat_sprintf(L",%u", v_s1);
				}
				break;
			case  4:	//LONG
				if (count>1) {
					p = fs->Position;
					fs->Seek(checked_tiff_offset(fs, top, v_ui,
						static_cast<unsigned __int64>(count) * 4), soFromBeginning);
					for (std::uint32_t i=0; i<count; i++) {
						if (i>0) val_str += L",";
						val_str.cat_sprintf(L"%u", fsRead_int4(fs, bsw));
					}
					fs->Seek(p, soFromBeginning);
				}
				else if (count>0) {
					val_str = v_ui;
				}
				break;
			case  9:	//SLONG
				if (count>1) {
					p = fs->Position;
					fs->Seek(checked_tiff_offset(fs, top, v_ui,
						static_cast<unsigned __int64>(count) * 4), soFromBeginning);
					for (std::uint32_t i=0; i<count; i++) {
						if (i>0) val_str += L",";
						val_str.cat_sprintf(L"%d", fsRead_int4(fs, bsw));
					}
					fs->Seek(p, soFromBeginning);
				}
				else if (count>0) {
					val_str = v_si;
				}
				break;

			case  2:	//ASCII
				if (count<=4) {
					char inline_value[5] = {};
					std::memcpy(inline_value, vbuf, count);
					val_str = inline_value;
				}
				else {
					auto sbuf = std::make_unique<char[]>(static_cast<size_t>(count) + 1);
					p = fs->Position;
					fs->Seek(checked_tiff_offset(fs, top, v_ui, count), soFromBeginning);
					fs->ReadBuffer(sbuf.get(), static_cast<int>(count));
					sbuf[count] = '\0';
					fs->Seek(p, soFromBeginning);
					val_str = sbuf.get();
				}
				if (tag==36867 && val_str.Length()==19) {	// 撮影日時
					val_str[5] = L'/';  val_str[8] = L'/';
				}
				break;

			case  5:	//RATIONAL
				p = fs->Position;
				fs->Seek(checked_tiff_offset(fs, top, v_ui,
					static_cast<unsigned __int64>(count) * 8), soFromBeginning);
				for (std::uint32_t i=0; i<count; i++) {
					if (i>0) val_str += L",";
					unsigned int n0 = (unsigned int)fsRead_int4(fs, bsw);
					unsigned int n1 = (unsigned int)fsRead_int4(fs, bsw);
					if (SameStr(id, L"GPS:"))	//GPS
						val_str.cat_sprintf(L"%.8f", (n0>0 && n1>0)? 1.0*n0/n1 : 0.0);
					else if (tag==33437)		//F
						val_str.cat_sprintf(L"%.1f", (n0>0 && n1>0)? 1.0*n0/n1 : 0.0);
					else if (tag==37386)		//焦点距離
						val_str.cat_sprintf(L"%umm", (n0>0 && n1>0)? (int)((1.0*n0/n1) + 0.5) : 0);
					else if (SameStr(id, L"NK:") && tag==132) {	//レンズ
						if (n0>0 && n1>0) {
							if (i<2)
								val_str.cat_sprintf(L"%u", (n0>0 && n1>0)? (int)((1.0*n0/n1)+0.5) : 0);	//焦点距離
							else
								val_str.cat_sprintf(L"%.1f", (n0>0 && n1>0)? 1.0*n0/n1 : 0.0);			//F
						}
						if (i==3) {
							TStringDynArray ibuf = get_csv_array(val_str, 4, true);
							val_str = (ibuf[0]==ibuf[1])? ibuf[0] : tmp.sprintf(L"%s-%s", ibuf[0].c_str(), ibuf[1].c_str());
							val_str += L"mm F/";
							val_str += (ibuf[2]==ibuf[3])? ibuf[2] : tmp.sprintf(L"%s-%s", ibuf[2].c_str(), ibuf[3].c_str());
						}
					}
					else {
						if (n0>0 && n1>0) {
							for (int j=0; j<4; j++) {
								unsigned int nn;
								switch (j) {
								case 0: nn = 10; break;
								case 1: nn =  2; break;
								case 2: nn =  3; break;
								case 3: nn =  5; break;
								}
								while (n0>=nn && n1>=nn) {
									if (n0%nn!=0 || n1%nn!=0) break;
									n0/=nn; n1/=nn;
								}
							}
							if (n0>=n1 && n0%n1==0) {
								val_str.cat_sprintf(L"%u", n0/n1);
							}
							else {
								float r = 1.0*n0/n1;
								if (r>0 && r<0.25001) {
									double reciprocal = 0.5 + 1.0/r;
									if (reciprocal<=std::numeric_limits<unsigned int>::max())
										val_str.cat_sprintf(L"1/%u", static_cast<unsigned int>(reciprocal));
									else
										val_str.cat_sprintf(L"%u/%u", n0, n1);
								}
								else {
									val_str.cat_sprintf(L"%u/%u", n0, n1);
								}
							}
						}
						else {
							val_str += L"0";
						}
					}
				}
				fs->Seek(p, soFromBeginning);
				break;

			case 10:	//SRATIONAL
				p = fs->Position;
				fs->Seek(checked_tiff_offset(fs, top, v_ui,
					static_cast<unsigned __int64>(count) * 8), soFromBeginning);
				for (std::uint32_t i=0; i<count; i++) {
					if (i>0) val_str += L",";

					int n0 = fsRead_int4(fs, bsw);
					int n1 = fsRead_int4(fs, bsw);

					for (int j=0; j<4; j++) {
						int nn;
						switch (j) {
						case 0: nn = 10; break;
						case 1: nn =  2; break;
						case 2: nn =  3; break;
						case 3: nn =  5; break;
						}
						while (n0>=nn && n1>=nn) {
							if (n0%nn!=0 || n1%nn!=0) break;
							n0/=nn; n1/=nn;
						}
					}

					if (tag==37380) {	//露光補正
						if (n0==0 || n1==0)
							val_str += L"0.0";
						else
							val_str.cat_sprintf(L"%+.1f", 1.0*n0/n1);
					}
					else if (n0==0 || n1==0) {
						val_str += L"0";
					}
					else if (n0!=std::numeric_limits<int>::min()
						&& n1!=std::numeric_limits<int>::min()
						&& abs(n0)>=abs(n1) && n0%n1==0) {
						val_str.cat_sprintf(L"%d", n0/n1);
					}
					else {
						float r = 1.0*n0/n1;
						if (r>0 && r<0.25001) {
							double reciprocal = 0.5 + 1.0/r;
							if (reciprocal<=std::numeric_limits<int>::max())
								val_str.cat_sprintf(L"1/%d", static_cast<int>(reciprocal));
							else
								val_str.cat_sprintf(L"%d/%d", n0, n1);
						}
						else {
							val_str.cat_sprintf(L"%d/%d", n0, n1);
						}
					}
				}
				fs->Seek(p, soFromBeginning);
				break;

			case 7:	//UNDEFINED
				switch (tag) {
				case 36864:	//Exif Version
				case 40960:	//FlashPixVersion
					vbuf[4] = '\0';
					val_str = (char*)vbuf;
					break;
				case 37121:	//ComponentsConfiguration
					val_str.sprintf(L"%u,%u,%u,%u", vbuf[0], vbuf[1], vbuf[2], vbuf[3]);
					break;
				default:
					val_str = v_ui;
				}
				break;
			}
		}

		val_str = val_str.Trim();
		if (!val_str.IsEmpty()) lst->Add(tmp.sprintf(L"%s%u=%s", id.c_str(), tag, val_str.c_str()));
	}
}

//---------------------------------------------------------------------------
//項目内容の書式を整える
//---------------------------------------------------------------------------
void EXIF_format_inf(UnicodeString fext, TStringList *lst)
{
	if (!lst) return;

	UnicodeString vnam, vstr, tmp;

	vnam = L"274";
	int idx  = lst->IndexOfName(vnam);
	if (idx!=-1) {
		vstr = lst->Values[vnam];
		if (!vstr.IsEmpty()) {
			vstr = get_word_i_idx(L"0 ?|1 横(そのまま)|2 横(左右反転)|3 横(180度回転)|4 横(上下反転)|5 縦(左右反転 + 270度回転)|6 縦(90度回転)|7 縦(左右反転 + 90度回転)|8 縦(270度回転)", vstr.ToIntDef(0));
			lst->Add(tmp.sprintf(L"%sL=%s", vnam.c_str(), vstr.c_str()));
		}
	}

	//ISO
	vnam = L"34855";
	vstr = EmptyStr;
	idx  = lst->IndexOfName(vnam);
	if (test_FileExt(fext, L".rw2")) vstr = lst->Values[L"23"];
	if (vstr.IsEmpty()) vstr = lst->Values[vnam];
	if (vstr.IsEmpty() || SameStr(vstr, L"0")) vstr = get_tkn_r(lst->Values[L"NK:2"], L',');
	if (!vstr.IsEmpty()) {
		if (idx!=-1) lst->ValueFromIndex[idx] = vstr;
		else		 lst->Add(tmp.sprintf(L"%s=%s", vnam.c_str(), vstr.c_str()));
	}

	//露出時間
	vnam = L"33434";
	vstr = lst->Values[vnam];
	if (!vstr.IsEmpty()) lst->Add(tmp.sprintf(L"%sU=%s秒", vnam.c_str(), vstr.c_str()));

	//露出プログラム
	vnam = L"34850";
	idx  = lst->IndexOfName(vnam);
	if (idx!=-1) {
		vstr = lst->Values[vnam];
		if (!vstr.IsEmpty()) {
			int n = vstr.ToIntDef(0);
			vstr = get_word_i_idx(
				L"不明|マニュアル|ノーマル|絞り優先|シャッター優先|Creative|Action|ポートレート|ランドスケープ", n);
			if (vstr.IsEmpty()) vstr = L"不明";
			lst->Add(tmp.sprintf(L"%sL=%s", vnam.c_str(), vstr.c_str()));
		}
	}

	//測光方式
	vnam = L"37383";
	idx  = lst->IndexOfName(vnam);
	if (idx!=-1) {
		vstr = lst->ValueFromIndex[idx];
		if (!vstr.IsEmpty()) {
			int n = vstr.ToIntDef(0);
			if (n==255) {
				vstr = L"その他";
			}
			else {
				vstr = get_word_i_idx(L"不明|平均|中央重視|スポット|マルチスポット|分割測光|部分測光", n);
				if (vstr.IsEmpty()) vstr = L"不明";
			}
			lst->ValueFromIndex[idx] = vstr;
		}
	}

	//フラッシュ
	vnam = L"37385";
	idx  = lst->IndexOfName(vnam);
	if (idx!=-1) {
		vstr = lst->ValueFromIndex[idx];
		if (!vstr.IsEmpty()) {
			vstr.sprintf(L"%s", ((vstr.ToIntDef(0) & 1)==1)? L"ON" : L"OFF");
			lst->ValueFromIndex[idx] = vstr;
		}
	}

	//WB
	vnam = L"CN:4.7";
	idx  = lst->IndexOfName(vnam);
	if (idx!=-1) {
		vstr = lst->ValueFromIndex[idx];
		if (!vstr.IsEmpty()) {
			vstr = get_word_i_idx(
				L"Auto|Sunny|Cloudy|Tungsten|Fluorescent|Flash|Custom|Black & White|Shade|Manual", vstr.ToIntDef(-1));
			lst->ValueFromIndex[idx] = vstr;
		}
	}

	//LensModel
	vstr = lst->Values[L"42036"];
	if (vstr.IsEmpty()) {
		//Nikon
		vstr = lst->Values[L"NK:132"];
		if (vstr.IsEmpty()) {
			//Canon (焦点距離のみ)
			vstr = lst->Values[L"CN:1.23"];
			if (!vstr.IsEmpty()) {
				int t = vstr.ToIntDef(0);				//T端
				int w = get_ListIntVal(lst, L"CN:1.24");	//W端
				int u = get_ListIntVal(lst, L"CN:1.25");	//換算単位
				if (t>0 && w>0 && u>0) {
					t /=u; w /= u;
					vstr = w;
					if (w!=t) vstr.cat_sprintf(L"-%u", t);
					vstr += L"mm";
				}
			}
		}
		if (!vstr.IsEmpty()) lst->Add(tmp.sprintf(L"42036=%s", vstr.c_str()));
	}

	//GPS
	for (int i=0; i<2; i++) {
		UnicodeString ref  = lst->Values[(i==0)? L"GPS:1" : L"GPS:3"];
		if (ref.Length()!=1) continue;

		UnicodeString vnam;
		vnam.sprintf(L"%s", (i==0)? L"GPS:2" : L"GPS:4");
		idx  = lst->IndexOfName(vnam);	if (idx==-1) continue;
		vstr = lst->Values[vnam];		if (vstr.IsEmpty()) continue;
		TStringDynArray ibuf = get_csv_array(vstr, 3, true);

		try {
			double d = ibuf[0].ToDouble();
			double m = ibuf[1].ToDouble();
			double s = ibuf[2].ToDouble();
			//DEG
			double deg = d + m/60.0 + s/3600.0;
			vstr = (contained_wd_i(L"S|W", ref))? L"-" : L"";
			vstr.cat_sprintf(L"%.8f (", deg);
			//DMS
			m += modf(d, &d) * 60;
			s += modf(m, &m) * 60;
			vstr.cat_sprintf(L"%s%.0f°%.0f′%.2f″)", ref.c_str(), d, m, s);
		}
		catch (...) {
			vstr = EmptyStr;
		}

		lst->Strings[idx] = tmp.sprintf(L"%s=%s", vnam.c_str(), vstr.c_str());
	}
}

//---------------------------------------------------------------------------
// 指定ファイルの Exif 情報一覧を取得
//---------------------------------------------------------------------------
bool EXIF_GetInf(
	UnicodeString fnam,		//ファイル名
	TStringList *lst)		//結果格納リスト(タグNo.=文字列 形式)
{
	if (!lst) return false;
	lst->Clear();
	if (fnam.IsEmpty()) return false;
	if (!file_exists(fnam)) return false;

	UnicodeString fext = get_extension(fnam);
	bool isJpeg  = test_FileExt(fext, L".jpg.jpeg.jpe");
	bool isHeic	 = test_FileExt(fext, L".heic");
	bool isNikon = test_FileExt(fext, L".nef.nrw");
	bool isCR2	 = test_FileExt(fext, L".cr2");
	bool isCRW	 = test_FileExt(fext, L".crw");
	bool isRaf	 = test_FileExt(fext, L".raf");
	bool isX3f	 = test_FileExt(fext, L".x3f");

	unsigned char xbuf[16];
	UnicodeString itmbuf;

	try {
		if (isCRW) {
			if (!CIFF_GetInf(fnam, lst)) Abort();
		}
		else {
			auto fs = std::make_unique<TFileStream>(cv_ex_filename(fnam), fmOpenRead | fmShareDenyNone);
			TFileStream *fsp = fs.get();
			if (fs->Size<=0 || fs->Size>std::numeric_limits<int>::max()) Abort();

			int cfa_ofs = 0;
			int top = 0;
			if (isRaf) {
				if (!fsRead_check_char(fsp, "FUJIFILMCCD-RAW")) Abort();
				if (fs->Seek(84, soFromBeginning)!=84) Abort();
				top = fsRead_int4(fsp, true);		if (top<=0) Abort();
				fs->Seek(4, soFromCurrent);
				cfa_ofs = fsRead_int4(fsp, true);
			}
			else if (isX3f) {
				if (!fsRead_check_char(fsp, "FOVb")) Abort();
				int vi = fsRead_int2(fsp, false);
				int vj = fsRead_int2(fsp, false);
				int v = vj*10 + vi;
				top = (v>=40)? 0x300 : (v>22)? 104 + 160 : 72 + 160;
				lst->Add(itmbuf.sprintf(L"FOVbVer=%u.%u", vj, vi));
				if (fs->Seek(top, soFromBeginning)!=top) Abort();
				fs->Seek((v>=40)? 40 : 28, soFromBeginning);
				int w = fsRead_int4(fsp, false);
				int h = fsRead_int4(fsp, false);
				int r = fsRead_int4(fsp, false);
				if (r==90 || r==270) std::swap(w, h);
				if (w>0 && h>0) {
					lst->Add(itmbuf.sprintf(L"X3F:256=%u", w));
					lst->Add(itmbuf.sprintf(L"X3F:257=%u", h));
				}
				if (fs->Seek(top, soFromBeginning)!=top) Abort();
				if (!fsRead_check_char(fsp, "SECi")) Abort();
				top += 28;
			}

			if (fs->Seek(top, soFromBeginning)!=top) Abort();

			if (isRaf || isX3f) {
				//APP1
				if (fs->Read(xbuf, 4)<4) Abort();
				if (xbuf[0]!=0xff || xbuf[1]!=0xd8 || xbuf[2]!=0xff || xbuf[3]!=0xe1) Abort();
				fs->Seek(2, soFromCurrent);
				if (!fsRead_check_char(fsp, "Exif")) Abort();
				fs->Seek(2, soFromCurrent);
				top += 12;
			}
			else if (isJpeg) {
				if (fs->Read(xbuf, 4)<4) Abort();
				if (xbuf[0]!=0xff || xbuf[1]!=0xd8 || xbuf[2]!=0xff) Abort();
				//先頭がAPP0
				if (xbuf[3]==0xe0) {
					//APP0をスキップ
					int len = fsRead_int2(fsp, true);
					if (len<2 || !stream_range_is_valid(fsp, fs->Position,
						static_cast<unsigned int>(len - 2))) Abort();
					fs->Seek(len - 2, soFromCurrent);
					//APP1
					if (fs->Read(xbuf, 2)<2) Abort();
					if (xbuf[0]!=0xff || xbuf[1]!=0xe1) Abort();
					fs->Seek(2, soFromCurrent);
					if (!fsRead_check_char(fsp, "Exif")) Abort();
					fs->Seek(2, soFromCurrent);
					top = fs->Position;
				}
				//先頭がAPP1
				else if (xbuf[3]==0xe1) {
					fs->Seek(2, soFromCurrent);
					if (!fsRead_check_char(fsp, "Exif")) Abort();
					fs->Seek(2, soFromCurrent);
					top = fs->Position;
				}
				else Abort();
			}
			else if (isHeic) {
				int bsz = fsRead_int4(fsp, true);	//Boxサイズ
				if (bsz!=24) Abort();
				if (!fsRead_check_char(fsp, "ftyp")) Abort();
				//meta
				fs->Seek(24, soFromBeginning);
				bsz = fsRead_int4(fsp, true);
				if (bsz<8 || !stream_range_is_valid(fsp, 24, static_cast<unsigned int>(bsz))) Abort();
				if (!fsRead_check_char(fsp, "meta")) Abort();
				//mdat
				fs->Seek(static_cast<__int64>(24) + bsz, soFromBeginning);
				fs->Seek(4, soFromCurrent);
				if (!fsRead_check_char(fsp, "mdat")) Abort();
				fs->Seek(8, soFromCurrent);
				bsz = fsRead_int4(fsp, true);
				if (bsz>6) {
					if (!stream_range_is_valid(fsp, fs->Position,
						static_cast<unsigned __int64>(bsz) + 4)) Abort();
					fs->Seek(bsz, soFromCurrent);
					bsz = fsRead_int4(fsp, true);
				}
				if (bsz==6) {
					if (!fsRead_check_char(fsp, "Exif")) Abort();
					fs->Seek(2, soFromCurrent);
					top = fs->Position;
				}
				else Abort();
			}

			//Byte Order
			bool BigEndian;
			if (fs->Read(xbuf, 2)<2) Abort();
			if		(xbuf[0]==0x4d && xbuf[1]==0x4d) BigEndian = true;
			else if (xbuf[0]==0x49 && xbuf[1]==0x49) BigEndian = false;
			else Abort();

			//Magic Number
			int magic_no = fsRead_int2(fsp, BigEndian);
			if (test_FileExt(fext, L".rw2.raw")) {
				if (magic_no!=0x0055) Abort();
			}
			else if (test_FileExt(fext, L".orf")) {
				if (magic_no!=0x4f52 && magic_no!=0x5352) Abort();
			}
			else if (magic_no!=0x002a) Abort();

			//0th IFD
			int idf_ofs = fsRead_int4(fsp, BigEndian);
			if (idf_ofs<0) Abort();
			fs->Seek(checked_tiff_offset(fsp, top, static_cast<std::uint32_t>(idf_ofs), 2),
				soFromBeginning);
			EXIF_get_idf_inf(fsp, top,  BigEndian, lst);

			//Exif IFD
			UnicodeString tmpstr = lst->Values[L"34665"];
			if (!tmpstr.IsEmpty()) {
				idf_ofs = tmpstr.ToIntDef(0);
				if (idf_ofs>0) {
					fs->Seek(checked_tiff_offset(fsp, top,
						static_cast<std::uint32_t>(idf_ofs), 2), soFromBeginning);
					EXIF_get_idf_inf(fsp, top, BigEndian, lst);
				}
			}

			//SubIFD
			tmpstr = lst->Values[L"330"];
			if (!tmpstr.IsEmpty()) {
				TStringDynArray t_lst = SplitString(tmpstr, L",");
				//Sub-0
				idf_ofs = (t_lst.Length>0)? t_lst[0].ToIntDef(0) : 0;
				if (idf_ofs>0) {
					fs->Seek(checked_tiff_offset(fsp, top,
						static_cast<std::uint32_t>(idf_ofs), 2), soFromBeginning);
					EXIF_get_idf_inf(fsp, top, BigEndian, lst, L"S0:");
					//プレビュー画像情報
					int typ  = get_ListIntVal(lst, L"S0:259");
					int ptr  = get_ListIntVal(lst, L"S0:513");
					int size = get_ListIntVal(lst, L"S0:514");
					if (typ==6 && ptr>0 && size>0) {
						if (!stream_range_is_valid(fsp, ptr, static_cast<unsigned int>(size))) Abort();
						fs->Seek(ptr, soFromBeginning);
						__int64 preview_end = static_cast<__int64>(ptr) + size;
						for (;;) {
							if (fs->Position>=preview_end) break;
							if (fs->Read(xbuf, 1)<1) break;
							if (xbuf[0]!=0xff) continue;
							if (fs->Read(xbuf, 1)<1) break;
							int mark = xbuf[0];
							if (mark>=0xd0 && mark<=0xd9) continue;	//SOI,EOI,RSTnはスキップ
							int seglen = fsRead_int2(fsp, true);
							if (seglen<2 || fs->Position + seglen - 2>preview_end) break;
							if (mark>=0xc0 && mark<=0xcf && mark!=0xc4 && mark!=0xc8) {
								//SOF
								if (seglen<7) break;
								fs->Seek(1, soFromCurrent);
								int h = fsRead_int2(fsp, true);
								int w = fsRead_int2(fsp, true);
								if (h>0 && w>0) {
									lst->Add(itmbuf.sprintf(L"SOF:256=%u", w));
									lst->Add(itmbuf.sprintf(L"SOF:257=%u", h));
								}
								break;
							}
							else fs->Seek(seglen - 2, soFromCurrent);
						}
					}
				}

				//Sub-1
				idf_ofs = (t_lst.Length>1)? t_lst[1].ToIntDef(0) : 0;
				if (idf_ofs>0) {
					fs->Seek(checked_tiff_offset(fsp, top,
						static_cast<std::uint32_t>(idf_ofs), 2), soFromBeginning);
					EXIF_get_idf_inf(fsp, top, BigEndian, lst, L"S1:");
				}

				//Sub-2
				idf_ofs = (t_lst.Length>2)? t_lst[2].ToIntDef(0) : 0;
				if (idf_ofs>0) {
					fs->Seek(checked_tiff_offset(fsp, top,
						static_cast<std::uint32_t>(idf_ofs), 2), soFromBeginning);
					EXIF_get_idf_inf(fsp, top, BigEndian, lst, L"S2:");
				}
			}

			//メーカーノート
			tmpstr = lst->Values[L"37500"];
			if (!tmpstr.IsEmpty()) {
				idf_ofs = tmpstr.ToIntDef(0);
				if (idf_ofs>0) {
					fs->Seek(checked_tiff_offset(fsp, top,
						static_cast<std::uint32_t>(idf_ofs), 2), soFromBeginning);
					//Nikon Type-3
					if (isNikon && fsRead_check_char(fsp, "Nikon") && fsRead_int2(fsp, true)==0x02) {
						fs->Seek(3 + 8, soFromCurrent);
						__int64 maker_top = static_cast<__int64>(top) + idf_ofs + 10;
						if (maker_top>std::numeric_limits<int>::max()) Abort();
						EXIF_get_idf_inf(fsp, static_cast<int>(maker_top), BigEndian, lst, L"NK:");
					}
					//Canon
					else if (isCR2) {
						int entn = fsRead_int2(fsp, false);
						for (int i=0; i<entn; i++) {
							int tag = fsRead_int2(fsp, false);	if (tag>4) break;
							int typ = fsRead_int2(fsp, false);
							int cnt = fsRead_int4(fsp, false);
							int ofs = fsRead_int4(fsp, false);
							if ((tag==1 || tag==4) && typ==3) {
								if (cnt<0 || ofs<0 || !stream_range_is_valid(fsp, ofs,
									static_cast<unsigned __int64>(cnt) * 2)) Abort();
								lst->Add(itmbuf.sprintf(L"CN:%u=%u,%u,%u",tag, typ, cnt, ofs));
								int p = fs->Seek(0, soFromCurrent);
								fs->Seek(ofs, soFromBeginning);
								for (int j=0; j<cnt; j++)
									lst->Add(itmbuf.sprintf(L"CN:%u.%u=%u",
												tag, j, fsRead_int2(fsp, false)));
								fs->Seek(p, soFromBeginning);
							}
						}
					}
				}
			}

			//FujiFilm(.raf) CFA Header
			if (isRaf && cfa_ofs>0) {
				UnicodeString val_str;
				if (fs->Seek(cfa_ofs, soFromBeginning)!=cfa_ofs) Abort();
				int n = fsRead_int4(fsp, true);	if (n==0) Abort();
				for (int i=0; i<n; i++) {
					int tag = fsRead_int2(fsp, true);	if (tag==0) break;
					int siz = fsRead_int2(fsp, true);	if (siz==0) break;
					if (tag==0x111) {	//公称RAW画像サイズ
						if (siz==4) {
							lst->Add(itmbuf.sprintf(L"CFA:257=%u", fsRead_int2(fsp, true)));
							lst->Add(itmbuf.sprintf(L"CFA:256=%u", fsRead_int2(fsp, true)));
						}
						break;
					}
					else fs->Seek(siz, soFromCurrent);
				}
			}

			//GPS
			tmpstr = lst->Values[L"34853"];
			if (!tmpstr.IsEmpty()) {
				idf_ofs = tmpstr.ToIntDef(0);
				if (idf_ofs>0) {
					fs->Seek(checked_tiff_offset(fsp, top,
						static_cast<std::uint32_t>(idf_ofs), 2), soFromBeginning);
					EXIF_get_idf_inf(fsp, top, BigEndian, lst, L"GPS:");
				}
			}
		}

		EXIF_format_inf(fext, lst);
		return true;
	}
	catch (...) {
		lst->Clear();
		return false;
	}
}

//---------------------------------------------------------------------------
//Exifリストから画像サイズを取得
//---------------------------------------------------------------------------
bool Exif_GetImgSize(TStringList *lst, UnicodeString fext, unsigned int *w, unsigned int *h)
{
	if (!lst || !w || !h) return false;
	*w = 0;
	*h = 0;

	UnicodeString w_str, h_str;

	//RW2
	if (test_FileExt(fext, L".rw2.raw") && !lst->Values[L"4"].IsEmpty()) {
		w_str = lst->Values[L"2"]; h_str = lst->Values[L"3"];
		int s_w = get_ListIntVal(lst, L"7") - get_ListIntVal(lst, L"5");
		if (s_w>0) w_str = s_w;
		int s_h = get_ListIntVal(lst, L"6") - get_ListIntVal(lst, L"4");
		if (s_h>0) h_str = s_h;
	}
	//X3F
	else if (test_FileExt(fext, L".x3f") && !lst->Values[L"X3F:256"].IsEmpty()) {
		w_str = lst->Values[L"X3F:256"]; h_str = lst->Values[L"X3F:257"];
	}
	//RAF (CFA)
	else if (!lst->Values[L"CFA:256"].IsEmpty()) {
		w_str = lst->Values[L"CFA:256"]; h_str = lst->Values[L"CFA:257"];
	}
	else {
		int wd = 0, hi = 0;
		if (!ListVal_is_empty(lst, L"40962")) {
			wd = get_ListIntVal(lst, L"40962");
			hi = get_ListIntVal(lst, L"40963");
		}

		if (!test_FileExt(fext, L".jpg.jpeg.jpe") || wd==0 || hi==0) {
			if (!ListVal_is_empty(lst, L"S2:256")) {
				wd = std::max(get_ListIntVal(lst, L"S2:256"), wd);
				hi = std::max(get_ListIntVal(lst, L"S2:257"), hi);
			}
			if (!ListVal_is_empty(lst, L"S1:256")) {
				wd = std::max(get_ListIntVal(lst, L"S1:256"), wd);
				hi = std::max(get_ListIntVal(lst, L"S1:257"), hi);
			}
			if (!ListVal_is_empty(lst, L"S0:256")) {
				wd = std::max(get_ListIntVal(lst, L"S0:256"), wd);
				hi = std::max(get_ListIntVal(lst, L"S0:257"), hi);
			}
			if (!ListVal_is_empty(lst, L"256")) {
				wd = std::max(get_ListIntVal(lst, L"256"), wd);
				hi = std::max(get_ListIntVal(lst, L"257"), hi);
			}
		}

		if (wd>0 && hi>0) {
			w_str = wd;
			h_str = hi;
		}
	}

	if (w_str.IsEmpty() || h_str.IsEmpty()) return false;

	//NEF,NRW
	//実効サイズとサムネイルサイズを比較して画像サイズを設定
	if (test_FileExt(fext, L".nef.nrw") && !ListVal_is_empty(lst, L"SOF:256")) {
		double s0 = static_cast<double>(w_str.ToIntDef(0)) * h_str.ToIntDef(0);
		double s1 = static_cast<double>(get_ListIntVal(lst, L"SOF:256"))
			* get_ListIntVal(lst, L"SOF:257");
		if (s1>0.0 && fabs(s0/s1 - 1.0)<0.05) {	//***
			w_str = lst->Values[L"SOF:256"];
			h_str = lst->Values[L"SOF:257"];
		}
	}

	//方向
	if (!test_FileExt(fext, L".3fr")) {
		int ori = get_ListIntVal(lst, L"274");
		if (ori==6 || ori==8) std::swap(w_str, h_str);
	}

	int width = w_str.ToIntDef(0);
	int height = h_str.ToIntDef(0);
	if (width<=0 || height<=0) return false;
	*w = static_cast<unsigned int>(width);
	*h = static_cast<unsigned int>(height);
	return true;
}

//---------------------------------------------------------------------------
//ファイルのExif撮影日時を取得
//---------------------------------------------------------------------------
bool EXIF_GetExifTime(UnicodeString fnam, TDateTime &dt)
{
	bool res = false;
	auto taglst = std::make_unique<TStringList>();
	if (EXIF_GetInf(fnam, taglst.get())) {
		UnicodeString tstr = taglst->Values[L"36867"];	// = 撮影日時
		if (tstr.Length()==19) {
			try {
				dt	= str_to_DateTime(tstr);
				res = true;
			}
			catch (EConvertError &e) {
				;
			}
		}
	}
	return res;
}

//---------------------------------------------------------------------------
//ファイルのExif撮影日時を指定書式で取得
//---------------------------------------------------------------------------
UnicodeString EXIF_GetExifTimeStr(UnicodeString fnam, UnicodeString format)
{
	UnicodeString ret_str;
	TDateTime dt;
	if (EXIF_GetExifTime(fnam, dt)) ret_str = FormatDateTime(format, dt);
	return ret_str;
}

//---------------------------------------------------------------------------
//ファイルのタイムスタンプを Exif 撮影日時に
//---------------------------------------------------------------------------
bool EXIF_SetExifTime(UnicodeString fnam)
{
	bool ret = false;
	auto taglst = std::make_unique<TStringList>();
	if (EXIF_GetInf(fnam, taglst.get())) {
		UnicodeString tstr = taglst->Values[L"36867"];	// = 撮影日時
		if (tstr.Length()==19) {
			TDateTime dt;
			try {
				dt	= str_to_DateTime(tstr);
				ret = set_file_age(fnam, dt);
			}
			catch (EConvertError &e) {
				ret = false;
			}
		}
	}
	return ret;
}

//---------------------------------------------------------------------------
//JpegファイルからExif情報を削除
//  戻り値:  0=成功 -1=失敗 1=Exifなし
//---------------------------------------------------------------------------
int EXIF_DelJpgExif(
	UnicodeString fnam,		//対象ファイル名
	UnicodeString onam,		//出力ファイル名
	bool keep_time)			//タイムスタンプを維持
{
	try {
		if (fnam.IsEmpty() || onam.IsEmpty() || !file_exists(fnam)) Abort();

		//処理前にタイムスタンプを取っておく
		TDateTime ft;
		if (keep_time) ft = get_file_age(fnam);

		auto i_fs = std::make_unique<TFileStream>(cv_ex_filename(fnam), fmOpenRead | fmShareDenyNone);
		TFileStream *isp = i_fs.get();

		BYTE xbuf[32] = {};
		//APP1
		if (i_fs->Read(xbuf, 4)<4) Abort();
		if (xbuf[0]!=0xff || xbuf[1]!=0xd8 || xbuf[2]!=0xff || xbuf[3]!=0xe1) throw EAbort(L"NoExif");
		int app1_len = fsRead_int2(isp, true);
		if (app1_len<8) Abort();
		if (!fsRead_check_char(isp, "Exif")) Abort();
		i_fs->Seek(2, soFromCurrent);
		__int64 app1_ofs = static_cast<__int64>(app1_len) + 4;
		if (!stream_range_is_valid(isp, app1_ofs, 0)) Abort();
		__int64 img_size = i_fs->Size - app1_ofs;

		//Byte Order
		bool BigEndian;
		if (i_fs->Read(xbuf, 2)<2) Abort();
		if (xbuf[0]==0x4d) {
			if (xbuf[1]!=0x4d) Abort();
			BigEndian = true;
		}
		else if (xbuf[0]==0x49) {
			if (xbuf[1]!=0x49) Abort();
			BigEndian = false;
		}
		else Abort();

		//Magic Number
		if (fsRead_int2(isp, BigEndian)!=0x002a) Abort();

		//0th IFD
		int top = 12;
		int idf_ofs = fsRead_int4(isp, BigEndian);
		if (idf_ofs<0) Abort();
		i_fs->Seek(checked_tiff_offset(isp, top, static_cast<std::uint32_t>(idf_ofs), 2),
			soFromBeginning);
		auto i_lst = std::make_unique<TStringList>();
		EXIF_get_idf_inf(isp, top, BigEndian, i_lst.get());

		//解像度を取得
		int rm = 2, rx = 72, ry = 72;	//デフォルト 72dpi
		if (!ListVal_is_empty(i_lst.get(), L"296")) {
			rm = get_ListIntVal(i_lst.get(), L"296", 2);	//dpi
			rx = get_ListIntVal(i_lst.get(), L"282", 72);
			ry = get_ListIntVal(i_lst.get(), L"283", 72);
		}
		rx = std::min(std::max(rx, 1), 65535);
		ry = std::min(std::max(ry, 1), 65535);
		if (rm==3) rm = 2; else rm = 1;	//APP1用に変換

		//APP1をスキップ
		i_fs->Seek(app1_ofs, soFromBeginning);
		//メモリストリームにイメージをコピー
		auto ms = std::make_unique<TMemoryStream>();
		if (ms->CopyFrom(isp, img_size)<img_size) Abort();
		//入力ストリームを破棄
		i_fs.reset();

		//APP0を作成して書き込み
		auto o_fs = std::make_unique<TFileStream>(cv_ex_filename(onam), fmCreate);
		xbuf[0]  = 0xff; xbuf[1] = 0xd8;		//SOI
		xbuf[2]  = 0xff; xbuf[3] = 0xe0;		//APP0マーカ
		xbuf[4]  = 0x00; xbuf[5] = 0x10;
		xbuf[6]  = 'J'; xbuf[7] = 'F'; xbuf[8] = 'I'; xbuf[9] = 'F'; xbuf[10] = 0x00;
		xbuf[11] = 0x01; xbuf[12] = 0x01;		//バージョン1.01
		xbuf[13] = rm;							//解像度
		xbuf[14] = rx/256; xbuf[15] = rx%256;
		xbuf[16] = ry/256; xbuf[17] = ry%256;
		xbuf[18] = 0x00; xbuf[19] = 0x00;		//サムネイルなし
		o_fs->WriteBuffer(xbuf, 20);
		//イメージを書き込み
		o_fs->WriteBuffer(ms->Memory, ms->Size);
		//出力ストリームを破棄
		o_fs.reset();

		//タイムスタンプを設定
		if (keep_time && (int)ft>0) set_file_age(onam, ft);

		return 0;
	}
	catch (EAbort &e) {
		return SameText(e.Message, L"NoExif")? 1 : -1;
	}
	catch (...) {
		//エラー
		return -1;
	}
}
//---------------------------------------------------------------------------
