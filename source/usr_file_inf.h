/**
 * @file usr_file_inf.h
 * @brief 各種フォーマットのファイル情報を取得
 */
//---------------------------------------------------------------------------
#ifndef UsrFileInfH
#define UsrFileInfH

//---------------------------------------------------------------------------
#include "usr_arc.h"

//---------------------------------------------------------------------------
#define FILE_RBUF_SIZE	32768			//!< ファイル読み込み用バッファサイズ(32KB)
#define TXT_DETECT_SIZE	0x10000			//!< テキスト判定の読み込みサイズ(64KB)

//---------------------------------------------------------------------------
//ストリーム名
#define NYANFIDEF_ADS L":nyanfi.def"		//!< 設定情報
#define THUMB_JPG_ADS L":thumbnail.jpg"	//!< サムネイル画像
#define THUMB_TXT_ADS L":thumbnail.txt"	//!< サムネイル情報
#define FAVICON_ADS   L":favicon"

#define DROPBOX_ADS   L":com.dropbox.attrs"

//---------------------------------------------------------------------------
//拡張子
#define FEXT_ARCHIVE	FEXT_ZIP FEXT_7Z FEXT_TAR FEXT_RAR						//!< アーカイブ
#define FEXT_EXECUTE	L".exe.com.bat.cmd.msi.msu.lnk.scr"					//!< 実行可能
#define FEXT_JPEG		L".jpg.jpeg.jpe.jif.jfif"							//!< Jpeg
#define FEXT_META		L".wmf.emf"											//!< メタファイル
#define FEXT_DXF		L".dxf"											//!< ASCII DXF
#define FEXT_RAW		L".3fr.arw.cr2.crw.dng.erf.mef.nef.nrw.orf.pef.raf.raw.rw2.sr2.srw.x3f"
																				//!< RAW
#define FEXT_PSP		L".psp.pspimage"										//!< Paint Shop Pro
#define FEXT_WICSTD		FEXT_JPEG L".bmp.png.gif.tif.wdp.hdp"				//!< WICが標準で表示可能
#define FEXT_EXIF		FEXT_JPEG FEXT_RAW L".heic"							//!< Exif情報取得可能
#define FEXT_IMAGE		FEXT_WICSTD FEXT_RAW FEXT_META FEXT_DXF L".heic.webp"		//!< 画像
#define FEXT_WEBIMG		FEXT_JPEG L".gif.png.webp.ico"						//!< Webで用いられる画像
#define FEXT_FONT		L".ttf.ttc.fon.otf"									//!< フォント
#define FEXT_MCISND		L".wav.wma.mp3.mid.rmi"								//!< MCI対応サウンド
#define FEXT_VIDEO		L".avi.asf.flv.mkv.mov.mp4.mpg.mts.ogm.ts.m2ts.vob.webm.wmv"
																				//!< 動画

#define FEXT_DURATION	FEXT_MCISND FEXT_VIDEO L".cda.opus.flac"				//!< 長さを持つ
#define FEXT_ICONVIEW	L".exe.dll.bpl.dpl.cpl.ico.cur.ani"					//!< アイコン抽出可能
#define FEXT_ICON_CNT	L".exe.dll.bpl.dpl.cpl.ico.cur"						//!< アイコン数取得可能
#define FEXT_APPINFO	L".exe.dll.ax.rll.bpl.dpl.cpl.ocx.spi.sph.scr"		//!< アプリ情報取得可能
#define FEXT_INDIVICO	L".exe.ico.cur.ani.lnk.url.library-ms"				//!< 固有のアイコンを持つ

#define FEXT_CSV		L".csv.tsv"											//!< CSV

#define FEXT_TEXT		FEXT_PROGRAM FEXT_HTML FEXT_XML FEXT_CSV L".txt.ini.md.inf.json.def.log.nbt.bat.cmd.reg.cbproj.dfm.dsp.dsw.css.hhp.hex.m3u.m3u8.mot.wpl.yml.yaml"
																				//!< テキストファイル

#define FEXT_NONTEXT	L".ani.bin.chm.cur.hlp.ico.lnk.pdf.res.swf" FEXT_APPINFO FEXT_ARCHIVE FEXT_IMAGE FEXT_VIDEO FEXT_MCISND FEXT_FONT
																				//!< 非テキストファイル

#define FEXT_ARCVIEW	FEXT_TEXT L".ico.cur.wav.mp3"						//!< アーカイブ内表示

//---------------------------------------------------------------------------
#define FEXT_C_SRC	L".c.cc.cpp.cxx"
#define FEXT_C_HDR	L".h.hh.hpp.hxx"
#define FEXT_C_SH	FEXT_C_SRC FEXT_C_HDR
#define FEXT_PASCAL	L".pas.dpr.dpk.inc"

#define FEXT_PROGRAM	FEXT_C_SH FEXT_PASCAL L".ahk.as.asm.awk.bas.bsh.cgi.cs.d.fs.go.hs.hsp.inc.java.js.jsx.kt.kts.lisp.lsp.lua.mac.php.pl.pm.ps1.psm1.py.qml.rb.rc.drc.rs.sh.swift.scala.sql.st.vb.vbs.v.vhd.ts.PspScript"
															//!< プログラム

#define FEXT_HTML	L".htm.html.sht.shtm.shtml.hta.xhtml.xht.hhc.hhk.php"
															//!< HTML文書
#define FEXT_XML	L".xml.xsd.xsl.xslt.dtd.svg.rdf.manifest.library-ms.cdxml.ps1xml.ptxml.csproj.vbproj.vcxproj.cbproj.xaml"
															//!< XML

#define FEXT_NRM_REM	FEXT_C_SH L".as.cs.css.d.go.idl.java.js.jsx.kt.qml.rc.rs.scala.swift.ts.v"
															//!< コメントが // or /*～*/
#define FEXT_SMCL_REM	L".as.asm.h51.h32.hsp.nbt.qbt"	//!< コメントが ;

//---------------------------------------------------------------------------
bool test_ExifExt(UnicodeString fext);
bool test_HtmlExt(UnicodeString fext);
bool test_FontExt(UnicodeString fext);
bool test_LibExt(UnicodeString fext);
bool test_ExeExt(UnicodeString fext);
bool test_LnkExt(UnicodeString fext);
bool test_IcoExt(UnicodeString fext);
bool test_CurExt(UnicodeString fext);
bool test_AniExt(UnicodeString fext);
bool test_JpgExt(UnicodeString fext);
bool test_GifExt(UnicodeString fext);
bool test_PngExt(UnicodeString fext);
bool test_PspExt(UnicodeString fext);
bool test_MetaExt(UnicodeString fext);
bool test_MciSndExt(UnicodeString fext);
bool test_Mp3Ext(UnicodeString fext);
bool test_FlacExt(UnicodeString fext);
bool test_NbtExt(UnicodeString fext);
bool test_NwlExt(UnicodeString fext);
bool test_TxtExt(UnicodeString fext);
bool test_AppInfExt(UnicodeString fext);

//---------------------------------------------------------------------------
void add_list_errmsg(TStringList *lst, UnicodeString msg);

UnicodeString get_top_line(UnicodeString fnam, int code_page = 0);

UnicodeString get_id_str4(TFileStream *fs);
bool sea_chunk(TFileStream *fs, const char *s);
UnicodeString get_chunk_hdr(TFileStream *fs, unsigned int *size = nullptr);
UnicodeString get_chunk_list(TFileStream *fs, __int64 p = 12);
UnicodeString get_chunk_list(UnicodeString fnam, __int64 p = 12);

//---------------------------------------------------------------------------
void get_WavInf(UnicodeString fnam, TStringList *lst);
void get_OpusInf(UnicodeString fnam, TStringList *lst);
bool get_CdaInf(UnicodeString fnam, TStringList *lst, int *len = nullptr);
bool get_FlacInf(UnicodeString fnam, TStringList *lst = nullptr, int *len = nullptr, bool id_min = false);
bool get_FlacImage(UnicodeString fnam, Graphics::TBitmap *bmpimg, UnicodeString o_fnam = EmptyStr);

//---------------------------------------------------------------------------
UnicodeString get_wd_x_hi_str(int w, int h);
UnicodeString get_img_size_str(int w, int h, UnicodeString name = EmptyStr);

void get_JpgExInf(UnicodeString fnam, TStringList *lst);

bool get_ExifInf(UnicodeString fnam, TStringList *lst, int *ori = nullptr, unsigned int *i_wd = nullptr, unsigned int *i_hi = nullptr);
UnicodeString get_ExifInfStr(UnicodeString fnam, int *ori = nullptr, unsigned int *i_wd = nullptr, unsigned int *i_hi = nullptr);
UnicodeString get_ExifInfThumb(UnicodeString fnam, int *ori);
bool get_GpsInf(UnicodeString fnam, double *lat, double *lng);

void get_MetafileInf(UnicodeString fnam, TStringList *lst);
bool test_Png(UnicodeString fnam);
bool get_PngInf(UnicodeString fnam, TStringList *lst, unsigned int *i_wd = nullptr, unsigned int *i_hi = nullptr);
UnicodeString get_PngInfStr(UnicodeString fnam, unsigned int *i_wd = nullptr, unsigned int *i_hi = nullptr);
bool get_GifInf(UnicodeString fnam, TStringList *lst, unsigned int *i_wd = nullptr, unsigned int *i_hi = nullptr, int *i_cnt = nullptr);
bool get_WebpInf(UnicodeString fnam, TStringList *lst, unsigned int *i_wd = nullptr, unsigned int *i_hi = nullptr);
UnicodeString get_WebpInfStr(UnicodeString fnam, unsigned int *i_wd = nullptr, unsigned int *i_hi = nullptr);

bool get_PspInf(UnicodeString fnam, TStringList *lst, unsigned int *i_wd = nullptr, unsigned int *i_hi = nullptr);
bool get_PspThumbnail(UnicodeString fnam, Graphics::TBitmap *bmpimg);

//---------------------------------------------------------------------------
bool test_Icon(UnicodeString fnam, int size = 0);
void get_IconInf(UnicodeString fnam, TStringList* lst, int *ico_n = nullptr);
bool get_AniInf(UnicodeString fnam, TStringList *lst);

//---------------------------------------------------------------------------
void get_AppInf(UnicodeString fnam, TStringList *lst, bool check = true);
bool get_DllExpFunc(AnsiString fnam, TStringList *lst, int sort_mode = 0, int list_mode = 0);
void get_BorlandInf(UnicodeString fnam, TStringList *lst);
void get_TagsInf(UnicodeString fnam, TStringList *lst);

//---------------------------------------------------------------------------
void get_PdfVer(UnicodeString fnam, TStringList  *lst);

//---------------------------------------------------------------------------
UnicodeString get_html_header(UnicodeString fnam, int code_page = 0);
void get_HtmlInf(UnicodeString fnam, TStringList *lst);

//---------------------------------------------------------------------------
#define HASH_ID_STR	L"MD5|SHA1|SHA256|SHA384|SHA512|CRC32"

UnicodeString get_CRC32_str(UnicodeString fnam, bool only_1blk = false, bool prc_msg = false);
UnicodeString get_HashStr(UnicodeString fnam, ALG_ID algid, bool only_1blk = false, bool prc_msg = false);
UnicodeString get_HashStr(UnicodeString fnam, UnicodeString idstr, bool only_1blk = false, bool prc_msg = false);

UnicodeString get_TextHashStr(UnicodeString s, ALG_ID algid);
UnicodeString get_TextHashStr(UnicodeString s, UnicodeString idstr);

//---------------------------------------------------------------------------
int get_duration(UnicodeString fnam);

int get_filename_warn(UnicodeString fnam, TStringList *lst = nullptr, bool is_dir = false);

//---------------------------------------------------------------------------
int get_ADS_count(UnicodeString fnam);
void get_ADS_Inf(UnicodeString fnam, TStringList *lst);

//---------------------------------------------------------------------------
int get_ProcessingInf(UnicodeString fnam, TStringList *lst = nullptr, bool only_fnam = false);

UnicodeString get_AssocExeName(UnicodeString fext);

//---------------------------------------------------------------------------
#endif
