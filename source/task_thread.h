/**
 * @file task_thread.h
 * @brief タスク処理スレッド
 */
//---------------------------------------------------------------------------
#ifndef TaskThreadH
#define TaskThreadH

//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <memory>
#include <vector>
#include "usr_elevate.h"

class RemoteClient;

//---------------------------------------------------------------------------
/** @brief サーバーの一覧の 1 項目 */
struct RemoteEntry
{
	UnicodeString Name;
	bool	  IsDir  = false;
	bool	  IsLink = false;
	__int64   Size = 0;
	TDateTime Time;
};

//---------------------------------------------------------------------------
#define MIN_INTERVAL	1
#define WAIT_INTERVAL	50
#define SLOW_INTERVAL	500

//---------------------------------------------------------------------------
/**
 * @brief タスク設定
 */
class TaskConfig
{
private:
	std::unique_ptr<TStringList> TaskListOwner;
	std::unique_ptr<TStringList> UpdDirListOwner;

public:
	int  CopyMode;
	bool CopyAll;
	UnicodeString CopyFmt;
	int  DstPosMode;
	bool KeepTime;
	bool NoSubDir;

	TDateTime FilterTime;
	int  FilterMode;

	UnicodeString CmdStr;
	UnicodeString InfStr;
	UnicodeString DistPath;
	UnicodeString WorkList;

	UnicodeString CvImg_f_ext;
	int  CvImg_quality;
	int  CvImg_ycrcb;
	int  CvImg_cmp_mode;
	int  CvImg_scale_mode;
	int  CvImg_scale_prm1;
	int  CvImg_scale_prm2;
	int  CvImg_scale_opt;
	bool CvImg_from_clip;
	bool CvImg_not_use_prvw;
	bool CvImg_grayscale;
	TColor CvImg_mgn_color;
	int  CvImg_chg_name_mode;
	UnicodeString CvImg_chg_name_str;
	UnicodeString CvImg_clip_name;

	UnicodeString Bakup_inc_mask;
	UnicodeString Bakup_exc_mask;
	UnicodeString Bakup_skip_dir;
	bool Bakup_sub_sw;
	bool Bakup_mirror;

	bool Distribute_sw;

	bool DirComp_sw;
	bool DirComp_ext_sw;

	//FTP/SFTP の転送・削除 (RmtHostItem があればリモートのタスク)
	UnicodeString RmtHostItem;	//!< ホスト設定項目
	UnicodeString RmtHostKey;	//!< 登録済みの SFTP ホスト鍵
	UnicodeString RmtDir;		//!< 操作しているサーバー側のディレクトリ
	UnicodeString RmtAsciiExt;	//!< テキストモードで転送する拡張子
	int  RmtConnId;				//!< 操作を指示した画面の接続 (同じ接続は 1 件ずつ実行)
	bool RmtKeepTime;
	bool RmtToLower;

	TStringList *TaskList;		//!< TaskListOwner が所有するリストへの非所有ポインタ
	TStringList *UpdDirList;		//!< UpdDirListOwner が所有するリストへの非所有ポインタ

	TaskConfig();

	void Assign(const TaskConfig *cp);
};

//---------------------------------------------------------------------------
//タスク設定リスト (TList から継承)
//---------------------------------------------------------------------------
class TaskConfigList : public TList
{
private:
	TaskConfig * __fastcall Get(int Index)
	{
		return (TaskConfig*)(TList::Get(Index));
	}
	void __fastcall Put(int Index, TaskConfig *Item)
	{
		TList::Put(Index, Item);
	}

public:
	__fastcall TaskConfigList();
	__fastcall ~TaskConfigList();

	void __fastcall ClearAll();

	__property TaskConfig * Items[int Index] = {read=Get, write=Put};
};

//---------------------------------------------------------------------------
/**
 * @brief タスク処理スレッド
 */
class TTaskThread : public TThread
{
private:
	bool IsRemote;			//コピー/移動元・先がネットワークドライブ

	LARGE_INTEGER LastTransferred;
	__int64 SmplSize;
	DWORD LastCount;

	bool ErrCancel;

	//管理者権限での実行 (usr_elevate.cpp)
	std::unique_ptr<ElevatedOp> Elev;
	bool ElevAll;			//以後は確認なしで昇格する
	bool ElevDeclined;		//以後は昇格しない (スキップの一括指定、UAC の拒否)
	bool __fastcall AskElevate(const UnicodeString &op, const UnicodeString &path);
	bool __fastcall ElevCopyMove(const UnicodeString &src, const UnicodeString &dst, bool mov_sw, int &err);
	bool __fastcall ElevDelete(const UnicodeString &path, bool use_trash);
	bool __fastcall ElevMakeDir(const UnicodeString &dnam);
	void __fastcall ResetElevate();

	std::unique_ptr<TStringList> TaskObjList;

	//FTP/SFTP (remote_task.cpp)
	std::shared_ptr<RemoteClient> Remote;
	bool RemoteFailed;
	UnicodeString RemoteListDir;
	std::vector<RemoteEntry> RemoteList;
	void __fastcall Task_REMOTE(UnicodeString cmd, UnicodeString prm);
	bool __fastcall AskRemoteSame(const UnicodeString &src, __int64 src_size, TDateTime src_time,
		const UnicodeString &dst, __int64 dst_size, TDateTime dst_time, const UnicodeString &name);
	void __fastcall RemoteGet(const UnicodeString &path, const RemoteEntry &e, const UnicodeString &dst_dir);
	void __fastcall RemotePut(const UnicodeString &local, const UnicodeString &rmt_dir);
	void __fastcall RemoteDel(const UnicodeString &path, bool is_dir, bool is_link);

	static DWORD CALLBACK ProgressRoutine(
		LARGE_INTEGER TotalFileSize, LARGE_INTEGER TotalBytesTransferred,
		LARGE_INTEGER StreamSize, LARGE_INTEGER StreamBytesTransferred,
		DWORD dwStreamNumber, DWORD dwCallbackReason,
		HANDLE hSourceFile, HANDLE hDestinationFile, LPVOID lpData);

	DWORD __fastcall ProgressCore(LARGE_INTEGER TotalFileSize, LARGE_INTEGER TotalBytesTransferred);

	void __fastcall FinishTask();
	void __fastcall Execute();

	int  __fastcall GetFiles(UnicodeString pnam, UnicodeString mask, TStrings *lst, bool empSW = false, bool symSW = false, bool dateSW = true, bool is_sub = false);

	int  __fastcall GetFilesEx(UnicodeString pnam, UnicodeString inc_mask, UnicodeString exc_mask,
						TStrings *lst, bool subSW = false, UnicodeString skip_dir = EmptyStr, TStringList *d_lst = nullptr,
						bool symSW = false, bool dateSW = false);
	int  __fastcall GetFilesExCore(UnicodeString pnam, UnicodeString inc_mask, UnicodeString exc_mask,
						TStrings *lst, bool subSW, UnicodeString skip_dir, TStringList *d_lst, bool symSW, bool dateSW,
						const TStringDynArray &skip_dir_lst, const TStringDynArray &inc_msk_lst,
						const TStringDynArray &exc_msk_lst);

	void __fastcall GetDirs(UnicodeString pnam, TStrings *lst, bool is_sub = false);

	void __fastcall CPY_core(UnicodeString fnam, UnicodeString dst_path,
								bool mov_sw = false, bool remove_ro = false, TStringList *skip_list = nullptr);
	void __fastcall Task_CPY(UnicodeString prm, bool mov_sw = false);

	void __fastcall AddDebugLog(UnicodeString msg, UnicodeString info = EmptyStr);
	bool __fastcall EX_file_exists(UnicodeString fnam);
	bool __fastcall EX_dir_exists(UnicodeString dnam);
	bool __fastcall EX_set_writable(UnicodeString fnam);
	bool __fastcall EX_wait_file_ready(UnicodeString fnam);
	bool __fastcall EX_delete_File(UnicodeString fnam, bool use_trash = false);
	bool __fastcall EX_delete_Dir(UnicodeString dnam);

	void __fastcall DEL_core(UnicodeString fnam, bool use_trash, TStringList *skip_list = nullptr);
	void __fastcall DEL_dir_trash(UnicodeString dnam);
	void __fastcall DEL_dirs(UnicodeString pnam, TStringList *skip_list = nullptr);
	void __fastcall Task_DEL(UnicodeString prm, bool dateSW = true);

	void __fastcall CMPDEL_core(UnicodeString fnam, TStringList *skip_list = nullptr);
	void __fastcall Task_CMPDEL(UnicodeString prm);

	void __fastcall Task_CPYDIR(UnicodeString prm);

	void __fastcall Task_CVIMG(UnicodeString prm);
	void __fastcall Task_DLEXIF(UnicodeString prm);
	void __fastcall Task_EXTCHM(UnicodeString prm);

	void __fastcall Task_BACKUP(UnicodeString prm);

	TDateTime __fastcall SetDirTime(UnicodeString dnam);
	void __fastcall Task_DIRTIME(UnicodeString prm);

	void MakeCompList(UnicodeString dnam);
	void __fastcall Task_DIRCOMP(UnicodeString prm);

	void __fastcall AddLog(UnicodeString msg, bool must_log = false);

	std::unique_ptr<TMultiReadExclusiveWriteSynchronizer> TaskRWLock;
	std::unique_ptr<TaskConfig> ConfigOwner;

	//スレッドセーフを考慮したプロパティ
	bool FTaskReady;
	bool __fastcall GetTaskReady()
	{
		TaskRWLock->BeginRead();
		bool v = FTaskReady;
		TaskRWLock->EndRead();
		return v;
	}
	void __fastcall SetTaskReady(bool Value)
	{
		TaskRWLock->BeginWrite();
		FTaskReady = Value;
		TaskRWLock->EndWrite();
	}

	bool FTaskFinished;
	bool __fastcall GetTaskFinished()
	{
		TaskRWLock->BeginRead();
		bool v = FTaskFinished;
		TaskRWLock->EndRead();
		return v;
	}
	void __fastcall SetTaskFinished(bool Value)
	{
		TaskRWLock->BeginWrite();
		FTaskFinished = Value;
		TaskRWLock->EndWrite();
	}

	bool FTaskCancel;
	bool __fastcall GetTaskCancel()
	{
		TaskRWLock->BeginRead();
		bool v = FTaskCancel;
		TaskRWLock->EndRead();
		return v;
	}
	void __fastcall SetTaskCancel(bool Value)
	{
		TaskRWLock->BeginWrite();
		FTaskCancel = Value;
		TaskRWLock->EndWrite();
	}

	bool FTaskPause;
	bool __fastcall GetTaskPause()
	{
		TaskRWLock->BeginRead();
		bool v = FTaskPause;
		TaskRWLock->EndRead();
		return v;
	}
	void __fastcall SetTaskPause(bool Value)
	{
		TaskRWLock->BeginWrite();
		FTaskPause = Value;
		TaskRWLock->EndWrite();
	}

	bool FTaskAskSame;
	bool __fastcall GetTaskAskSame()
	{
		TaskRWLock->BeginRead();
		bool v = FTaskAskSame;
		TaskRWLock->EndRead();
		return v;
	}
	void __fastcall SetTaskAskSame(bool Value)
	{
		TaskRWLock->BeginWrite();
		FTaskAskSame = Value;
		TaskRWLock->EndWrite();
	}

	bool FTaskAskElev;
	bool __fastcall GetTaskAskElev()
	{
		TaskRWLock->BeginRead();
		bool v = FTaskAskElev;
		TaskRWLock->EndRead();
		return v;
	}
	void __fastcall SetTaskAskElev(bool Value)
	{
		TaskRWLock->BeginWrite();
		FTaskAskElev = Value;
		TaskRWLock->EndWrite();
	}

public:
	__property bool TaskReady	 = {read = GetTaskReady,	write = SetTaskReady};
	__property bool TaskFinished = {read = GetTaskFinished,	write = SetTaskFinished};	//!< タスクが終了
	__property bool TaskCancel	 = {read = GetTaskCancel,	write = SetTaskCancel};		//!< 中断
	__property bool TaskPause	 = {read = GetTaskPause,	write = SetTaskPause};		//!< 一旦停止
	__property bool TaskAskSame  = {read = GetTaskAskSame,	write = SetTaskAskSame};	//!< 同名ファイル処理を要求
	__property bool TaskAskElev  = {read = GetTaskAskElev,	write = SetTaskAskElev};	//!< 管理者権限での実行の確認を要求

	UnicodeString ElevAskMsg;	//!< 確認の文面
	int  ElevAnswer;			//!< 確認の結果 (mrYes / mrNo / mrCancel)
	bool ElevApplyAll;			//!< 「すべてに適用」

	int Tag;
	int ID;

	bool TaskIsFast;			//!< 高速実行中
	bool ReqTaskSlow;			//!< 低速実行を要求
	bool DirDeleted;			//!< ディレクトリが削除された
	bool LnkDeleted;			//!< ハードリンクが削除された

	int  TaskTime;
	int  PreCount, SubCount, OkCount, SkipCount, RenCount, ErrCount;
	int  StartCount;

	int  Speed;					//!< 転送速度(byte/ms)
	int  RemCount;				//!< 残り時間(ms)
	__int64 CurTotalSize;

	UnicodeString CurFileName;	//!< 処理対象
	double CurProgress;			//!< 現在コピー/移動中ファイルの進捗率

	UnicodeString DstFileName;	//!< コピー/移動/変換先

	UnicodeString CurSrcName;	//!< コピー/移動元
	UnicodeString CurDstName;	//!< コピー/移動先

	UnicodeString FirstDstName;	//!< 最初にコピー/移動したファイル名
	UnicodeString LastDstName;	//!< その時点で最後にコピー/移動したファイル名

	TaskConfig *Config;			//!< ConfigOwner が所有する設定への非所有ポインタ

	bool IsSamePath;
	bool AskRemote;				//!< 同名確認の対象がサーバー上 (下の値を表示する)
	__int64 AskSrcSize, AskDstSize;
	TDateTime AskSrcTime, AskDstTime;
	UnicodeString CopyName;
	UnicodeString CloneName;
	UnicodeString CheckedDstPath;	//!< 存在を確認済みのコピー先ディレクトリ

	UnicodeString CmdName;

	/**
	 * @brief コンストラクタ
	 * @param CreateSuspended 
	 */
	__fastcall TTaskThread(bool CreateSuspended);

	/** @brief タスクの開始 */
	bool __fastcall TaskStart();

	void WaitIfPause()
	{
		while (TaskPause && !TaskCancel && !Terminated) Sleep(WAIT_INTERVAL);
	}
};
//---------------------------------------------------------------------------
extern int TaskIdCount;

#endif
