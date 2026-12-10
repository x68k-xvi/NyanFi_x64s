//----------------------------------------------------------------------//
// メモリマップドファイルクラス											//
//																		//
//----------------------------------------------------------------------//
#include "usr_file_ex.h"
#include "usr_mmfile.h"

//---------------------------------------------------------------------------
MemMapFile::MemMapFile()
{
	MapEnabled = true;
	Initialize();
}
//---------------------------------------------------------------------------
MemMapFile::~MemMapFile()
{
	Close();
}

//---------------------------------------------------------------------------
//読み取り専用の(MapEnabled=trueなら)メモリマップドファイルとして開く
//開けない場合はメモリに通常読み込み
//---------------------------------------------------------------------------
bool MemMapFile::OpenRO(UnicodeString fnam, __int64 top_adr, unsigned int max_size)
{
	Close();
	if (top_adr<0) {
		ErrMsg = L"ファイルの読込開始位置が不正です。";
		return false;
	}

	hFile = ::CreateFile(cv_ex_filename(fnam).c_str(), GENERIC_READ,
		FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile==INVALID_HANDLE_VALUE) {
		ErrMsg = SysErrorMessage(::GetLastError());
		return false;
	}

	LARGE_INTEGER file_size;
	if (!::GetFileSizeEx(hFile, &file_size)) {
		DWORD err = ::GetLastError();
		::CloseHandle(hFile);
		hFile = INVALID_HANDLE_VALUE;
		ErrMsg = SysErrorMessage(err);
		return false;
	}
	FileSize = file_size.QuadPart;
	if (FileSize==0) {
		::CloseHandle(hFile);
		hFile = INVALID_HANDLE_VALUE;
		BuffSize = 0;
		ByteBuff.Length = 0;
		if (top_adr==0) return true;
		ErrMsg = L"空ファイルには0以外の読込開始位置を指定できません。";
		return false;
	}
	else if (top_adr>=FileSize) {
		::CloseHandle(hFile);
		hFile = INVALID_HANDLE_VALUE;
		ErrMsg = L"ファイルの読込開始位置がファイルサイズ以上です。";
		return false;
	}

	SYSTEM_INFO si;
	::GetSystemInfo(&si);
	if (max_size==0) max_size = si.dwAllocationGranularity;
	if (max_size>MAX_MEMMAP_SIZE) max_size = MAX_MEMMAP_SIZE;
	BuffSize = (unsigned int)std::min<__int64>(FileSize - top_adr, max_size);

	if (MapEnabled) {
		hMap = ::CreateFileMapping(hFile, NULL, PAGE_READONLY, 0, 0, NULL);
		if (hMap) {
			//マップ開始位置をアロケーション粒度に合わせる
			DWORD offset = (DWORD)(top_adr % si.dwAllocationGranularity);
			__int64 map_top = top_adr - offset;
			DWORD top_adr_hi = (DWORD)((map_top >> 32) & 0xffffffffLL);
			DWORD top_adr_lo = (DWORD)(map_top & 0xffffffffLL);
			SIZE_T map_size = (SIZE_T)BuffSize + offset;
			pMapBase = (BYTE*)::MapViewOfFile(hMap, FILE_MAP_READ,
				top_adr_hi, top_adr_lo, map_size);
			if (pMapBase) {
				pPointer = pMapBase + offset;
				isMaped = true;
				return true;
			}
			ErrMsg = SysErrorMessage(::GetLastError());
		}
		else {
			ErrMsg = SysErrorMessage(::GetLastError());
		}
	}

	if (hMap) {
		::CloseHandle(hMap);
		hMap = NULL;
	}
	::CloseHandle(hFile);
	hFile = INVALID_HANDLE_VALUE;
	isMaped = false;

	//MapEnabled=false またはメモリマップに失敗した場合はメモリに通常読込
	try {
		if (MapEnabled && BuffSize>FAILED_BUF_SIZE) BuffSize = FAILED_BUF_SIZE;	//失敗したら8MB以下で読込
		auto fs = std::make_unique<TFileStream>(cv_ex_filename(fnam), fmOpenRead | fmShareDenyNone);
		ByteBuff.Length = BuffSize;
		fs->Seek(top_adr, (TSeekOrigin)soFromBeginning);
		System::LongInt read_size = fs->Read(ByteBuff, static_cast<System::LongInt>(BuffSize));
		if (read_size<=0) {
			BuffSize = 0;
			ByteBuff.Length = 0;
			ErrMsg = L"ファイルの読み込みに失敗しました。";
			return false;
		}
		BuffSize = static_cast<unsigned int>(read_size);
		ByteBuff.Length = BuffSize;
		ErrMsg = EmptyStr;
		return true;
	}
	catch (Exception &e) {
		ErrMsg = e.Message;
	}
	catch (...) {
		ErrMsg = L"ファイルの読み込みに失敗しました。";
	}
	BuffSize = 0;
	ByteBuff.Length = 0;
	return false;
}

//---------------------------------------------------------------------------
//初期化
//---------------------------------------------------------------------------
void MemMapFile::Initialize()
{
	hFile	 = INVALID_HANDLE_VALUE;
	hMap	 = NULL;
	pMapBase = NULL;
	pPointer = NULL;
	FileSize = 0;
	BuffSize = 0;
	ByteBuff.Length = 0;
	isMaped  = false;
	ErrMsg	 = EmptyStr;
}

//---------------------------------------------------------------------------
//閉じて初期化
//---------------------------------------------------------------------------
void MemMapFile::Close()
{
	if (pMapBase) ::UnmapViewOfFile(pMapBase);
	if (hMap)     ::CloseHandle(hMap);
	if (hFile!=INVALID_HANDLE_VALUE) ::CloseHandle(hFile);

	Initialize();
}
//---------------------------------------------------------------------------
