//----------------------------------------------------------------------//
// Susie 64bit Plug-in (SPH) 操作クラス									//
//   NyanFi 15.66 32bit版 spiunit.h をベースに SPH 対応へ改変			//
//----------------------------------------------------------------------//
#ifndef SpiUnitH
#define SpiUnitH

//---------------------------------------------------------------------------
#include <time.h>
#include <vector>

//---------------------------------------------------------------------------
#define SPI_CHECKSIZE	2048
#define SPH_FILE_MASK	L"*.SPH"

//---------------------------------------------------------------------------
//【要検証】fileInfo のメンバ幅
//	SPH 仕様では position/compsize/filesize が 64bit 幅に拡張されている前提で
//	定義している。実機で項目名やサイズが化ける場合は次の define を無効にして
//	32bit 幅（SPI と同一レイアウト）で試すこと。
//	判定は SpiUnit::DumpArchiveInfo() の出力で行える。
//---------------------------------------------------------------------------
#define SPH_FILEINFO_64BIT

#if defined(SPH_FILEINFO_64BIT)
  typedef unsigned __int64	sph_uint;
  typedef __int64			sph_int;
#else
  typedef unsigned long		sph_uint;
  typedef long				sph_int;
#endif

//---------------------------------------------------------------------------
#pragma pack(push, 1)
//---------------------------------------------------------------------------
typedef struct pic_info {
	sph_int  left, top;
	sph_int  width;
	sph_int  height;
	WORD	 x_density;
	WORD	 y_density;
	short	 color;
	HLOCAL	 info;
} pic_info;
//---------------------------------------------------------------------------
#pragma pack(pop)

//---------------------------------------------------------------------------
//	fileInfo / fileInfoW は 8 バイト境界 (末尾の crc の後に 4 バイトの余白)。
//	詰めて定義すると 2 件目以降がずれて、一覧が 1 件で終わる。
//---------------------------------------------------------------------------
#pragma pack(push, 8)
//---------------------------------------------------------------------------
typedef struct fileInfo
{
	unsigned char method[8];	//圧縮法
	sph_uint position;			//ファイル上での位置
	sph_uint compsize;			//圧縮されたサイズ
	sph_uint filesize;			//元のファイルサイズ
	time_t	 timestamp;			//更新日時
	char	 path[200];			//相対パス
	char	 filename[200];		//ファイルネーム
	unsigned long crc;			//CRC
} fileInfo;
//---------------------------------------------------------------------------
typedef struct fileInfoW
{
	unsigned char method[8];	//圧縮法
	sph_uint position;			//ファイル上での位置
	sph_uint compsize;			//圧縮されたサイズ
	sph_uint filesize;			//元のファイルサイズ
	time_t	 timestamp;			//更新日時
	wchar_t  path[200];			//相対パス
	wchar_t  filename[200];		//ファイルネーム
	unsigned long crc;			//CRC
} fileInfoW;
//---------------------------------------------------------------------------
#pragma pack(pop)

#if defined(SPH_FILEINFO_64BIT)
static_assert(sizeof(fileInfo)==448,  "fileInfo size mismatch");
static_assert(sizeof(fileInfoW)==848, "fileInfoW size mismatch");
#endif

//---------------------------------------------------------------------------
//	x64 では第2引数・コールバックの lData をポインタ幅にする必要がある。
//	32bit 版の long / DWORD のままだと切り詰められて動作しない。
//---------------------------------------------------------------------------
typedef int (CALLBACK *SPI_PROGRESS)(int, int, LONG_PTR);

typedef int (__stdcall *SPI_GetPluginInfo)(int infono, LPSTR buf, int buflen);
typedef int (__stdcall *SPI_GetPluginInfoW)(int infono, LPWSTR buf, int buflen);

typedef int (__stdcall *SPI_IsSupported)(LPCSTR filename, DWORD_PTR dw);
typedef int (__stdcall *SPI_IsSupportedW)(LPCWSTR filename, DWORD_PTR dw);

typedef int (__stdcall *SPI_GetPictureInfo)(LPCSTR buf, INT_PTR len,
					unsigned int flag, struct pic_info *lpInfo);
typedef int (__stdcall *SPI_GetPictureInfoW)(LPCWSTR buf, INT_PTR len,
					unsigned int flag, struct pic_info *lpInfo);

typedef int (__stdcall *SPI_GetPicture)(LPCSTR buf, INT_PTR len, unsigned int flag,
					HANDLE *pHBInfo, HANDLE *pHBm, SPI_PROGRESS lpPrgressCallback, LONG_PTR lData);
typedef int (__stdcall *SPI_GetPictureW)(LPCWSTR buf, INT_PTR len, unsigned int flag,
					HANDLE *pHBInfo, HANDLE *pHBm, SPI_PROGRESS lpPrgressCallback, LONG_PTR lData);

typedef int (__stdcall *SPI_ConfigurationDlg)(HWND hWnd, int function);

typedef int (__stdcall *SPI_GetArchiveInfo)(LPCSTR buf, INT_PTR len, unsigned int flag, HLOCAL *lphInf);
typedef int (__stdcall *SPI_GetArchiveInfoW)(LPCWSTR buf, INT_PTR len, unsigned int flag, HLOCAL *lphInf);
typedef int (__stdcall *SPI_GetFileInfo)(LPCSTR buf, INT_PTR len, LPCSTR filename,
					unsigned int flag, fileInfo *lpInfo);
typedef int (__stdcall *SPI_GetFileInfoW)(LPCWSTR buf, INT_PTR len, LPCWSTR filename,
					unsigned int flag, fileInfoW *lpInfo);
typedef int (__stdcall *SPI_GetFile)(LPCSTR src, INT_PTR len, LPSTR dest, unsigned int flag,
					SPI_PROGRESS prgressCallback, LONG_PTR lData);
typedef int (__stdcall *SPI_GetFileW)(LPCWSTR src, INT_PTR len, LPWSTR dest, unsigned int flag,
					SPI_PROGRESS prgressCallback, LONG_PTR lData);

//---------------------------------------------------------------------------
//書庫への書き込み (Susie の仕様にはない独自の export。axx68k が対応)
//  戻り値は 0 が成功。それ以外は ArcWriteErrorTextW で説明を取得する
typedef int (__stdcall *SPI_ArcWriteOpenW)(LPCWSTR arc, void **handle);
typedef int (__stdcall *SPI_ArcWriteAddW)(void *handle, LPCWSTR path, LPCWSTR hostFile, int overwrite);
typedef int (__stdcall *SPI_ArcWriteMkDirW)(void *handle, LPCWSTR path, LPCWSTR hostDir);
typedef int (__stdcall *SPI_ArcWriteDeleteW)(void *handle, LPCWSTR path);
typedef int (__stdcall *SPI_ArcWriteRmDirW)(void *handle, LPCWSTR path);
typedef int (__stdcall *SPI_ArcWriteRenameW)(void *handle, LPCWSTR from, LPCWSTR to);
typedef int (__stdcall *SPI_ArcWriteCloseW)(void *handle, int commit);
typedef int (__stdcall *SPI_ArcWriteErrorTextW)(int code, LPWSTR buf, int buflen);

//---------------------------------------------------------------------------
struct spi_info {
	HMODULE hDLL;
	SPI_GetPluginInfo		GetPluginInfo;
	SPI_GetPluginInfoW		GetPluginInfoW;
	SPI_IsSupported			IsSupported;
	SPI_IsSupportedW		IsSupportedW;
	SPI_GetPictureInfo		GetPictureInfo;
	SPI_GetPictureInfoW		GetPictureInfoW;
	SPI_GetPicture	 		GetPicture;
	SPI_GetPictureW	 		GetPictureW;
	SPI_ConfigurationDlg	ConfigurationDlg;

	SPI_GetArchiveInfo		GetArchiveInfo;
	SPI_GetArchiveInfoW		GetArchiveInfoW;
	SPI_GetFileInfo			GetFileInfo;
	SPI_GetFileInfoW		GetFileInfoW;
	SPI_GetFile				GetFile;
	SPI_GetFileW			GetFileW;

	//全部そろっている場合だけ設定する
	SPI_ArcWriteOpenW		ArcWriteOpenW;
	SPI_ArcWriteAddW		ArcWriteAddW;
	SPI_ArcWriteMkDirW		ArcWriteMkDirW;
	SPI_ArcWriteDeleteW		ArcWriteDeleteW;
	SPI_ArcWriteCloseW		ArcWriteCloseW;
	SPI_ArcWriteErrorTextW	ArcWriteErrorTextW;
	//改名と移動に必要 (無いプラグインもある)
	SPI_ArcWriteRmDirW		ArcWriteRmDirW;
	SPI_ArcWriteRenameW		ArcWriteRenameW;

	bool is_Arc;
	UnicodeString VerType;	//"00IN" or "00AM"
	UnicodeString FileName;
	UnicodeString FileInfo;
	UnicodeString FileExt;
	UnicodeString FileType;
};

//---------------------------------------------------------------------------
//SPIリスト (TList から継承)
//---------------------------------------------------------------------------
class TSpiList : public TList
{
private:
	spi_info * __fastcall Get(int Index)
	{
		return (spi_info*)(TList::Get(Index));
	}
	void __fastcall Put(int Index, spi_info *Item)
	{
		TList::Put(Index, Item);
	}

public:
	__fastcall TSpiList();
	__property spi_info * Items[int Index] = {read=Get, write=Put};
};

//---------------------------------------------------------------------------
//書庫内の項目
struct spi_item {
	UnicodeString name;		//書庫内の相対パス (区切りは "\"、ディレクトリも末尾に付けない)
	bool is_dir;
	__int64 size;
	time_t time;
	INT_PTR position;
};

//---------------------------------------------------------------------------
class SpiUnit
{
private:
	bool ExtractItem(spi_info *sp, UnicodeString arc_file, const spi_item &item, TMemoryStream *ms);
	bool ExtractToFile(spi_info *sp, UnicodeString arc_file, const spi_item &item, UnicodeString dst_nam);

public:
	UnicodeString SpiDir;
	TSpiList *PlgList;
	UnicodeString ErrMsg;
	TStringList *LoadLog;		//読み込み診断ログ

	SpiUnit(UnicodeString spidir);
	~SpiUnit();

	bool TestFExt(UnicodeString fext, bool is_arc = false);
	UnicodeString GetImgFExt();
	bool GetImgSize(UnicodeString fnam, unsigned int *w, unsigned int *h);
	spi_info* FindPlugin(UnicodeString fnam, bool is_arc = false);
	bool LoadImage(UnicodeString fnam, Graphics::TBitmap *bmp, spi_info *sp = NULL,
				   TColor trans_bg = Graphics::clNone, Graphics::TBitmap *mask = NULL);

	//書き込みに対応したプラグインの書庫か
	bool CanWrite(UnicodeString arc_file);
	//改名と移動にも対応しているか
	bool CanRename(UnicodeString arc_file);
	//1 項目を dst_nam に展開する。書けた大きさが一覧と違えば false
	bool SaveItem(UnicodeString arc_file, const spi_item &item, UnicodeString dst_nam);

	//書庫内の全項目を取得
	bool GetItems(UnicodeString arc_file, std::vector<spi_item> &items);
	//dnam 以下のファイルとディレクトリを取得
	void GetItemList(UnicodeString arc_file, UnicodeString dnam, TStrings *f_lst, TStrings *d_lst);

	bool UnPack(UnicodeString arc_file, UnicodeString fnam, TMemoryStream *ms);
	bool UnPack(UnicodeString arc_file, UnicodeString fnam, UnicodeString dst_dir);
	bool UnPack(UnicodeString arc_file, TStrings *f_lst, UnicodeString dst_dir);

	//構造体レイアウト検証用 (書庫の内容を文字列化して返す)
	UnicodeString DumpArchiveInfo(UnicodeString arc_file, int max_entry = 8);
};
//---------------------------------------------------------------------------
//書庫への書き込み。Open してから操作し、Close で確定する。
//Close せずに破棄すると、確定していない変更は捨てる
class SpiWriter
{
private:
	spi_info *Plugin;
	void *Handle;
	bool Check(int res);

public:
	UnicodeString ErrMsg;

	SpiWriter() : Plugin(NULL), Handle(NULL) {}
	~SpiWriter();

	//path は書庫内の相対パス (区切りは "\")
	bool Open(SpiUnit *spi, UnicodeString arc_file);
	bool AddFile(UnicodeString path, UnicodeString src_file, bool overwrite);
	bool MakeDir(UnicodeString path, UnicodeString src_dir);
	bool Delete(UnicodeString path);	//ディレクトリは中身ごと
	bool RemoveDir(UnicodeString path);	//空のディレクトリだけ
	bool Rename(UnicodeString from, UnicodeString to);
	bool Close();
};
//---------------------------------------------------------------------------
#endif
