//----------------------------------------------------------------------//
// NyanFi x64 VCL Style													//
//----------------------------------------------------------------------//
#include <Vcl.Styles.hpp>
#include <Vcl.Themes.hpp>
#include "UserFunc.h"

USEFORM("ShareDlg.cpp", NetShareDlg);
USEFORM("Splash.cpp", SplashForm);
USEFORM("SameDlg.cpp", SameNameDlg);
USEFORM("PrnImgDlg.cpp", PrintImgDlg);
USEFORM("RegExChk.cpp", RegExChecker);
USEFORM("RenDlg.cpp", RenameDlg);
USEFORM("TabDlg.cpp", TabSetDlg);
USEFORM("TagDlg.cpp", TagManDlg);
USEFORM("TaskDlg.cpp", TaskManDlg);
USEFORM("SyncDlg.cpp", RegSyncDlg);
USEFORM("SrtModDlg.cpp", SortModeDlg);
USEFORM("SubView.cpp", SubViewer);
USEFORM("PreSameDlg.cpp", PreSameNemeDlg);
USEFORM("MaskDlg.cpp", PathMaskDlg);
USEFORM("MaskSelDlg.cpp", MaskSelectDlg);
USEFORM("MemoFrm.cpp", MemoForm);
USEFORM("KeyDlg.cpp", KeyListDlg);
USEFORM("LoupeFrm.cpp", LoupeForm);
USEFORM("MainFrm.cpp", NyanFiForm);
USEFORM("OptDlg.cpp", OptionDlg);
USEFORM("PackDlg.cpp", PackArcDlg);
USEFORM("ModalScr.cpp", ModalScrForm);
USEFORM("NewDlg.cpp", NewFileDlg);
USEFORM("XmlView.cpp", XmlViewer);
USEFORM("UserMdl.cpp", UserModule); /* TDataModule: File Type */
USEFORM("DiffDlg.cpp", DiffDirDlg);
USEFORM("DirDlg.cpp", RegDirDlg);
USEFORM("DistrDlg.cpp", DistributionDlg);
USEFORM("DebugFrm.cpp", DebugForm);
USEFORM("CsvRecFrm.cpp", CsvRecForm);
USEFORM("CvEncDlg.cpp", CvTxtEncDlg);
USEFORM("CvImgDlg.cpp", CvImageDlg);
USEFORM("EditHistDlg.cpp", EditHistoryDlg);
USEFORM("EditItem.cpp", EditItemDlg);
USEFORM("ExeDlg.cpp", ExeCmdDlg);
USEFORM("DuplDlg.cpp", FindDuplDlg);
USEFORM("DotDlg.cpp", DotNyanDlg);
USEFORM("DriveDlg.cpp", SelDriveDlg);
USEFORM("DrvGraph.cpp", DriveGraph);
USEFORM("CreDirsDlg.cpp", CreateDirsDlg);
USEFORM("BitmapFrm.cpp", BitmapForm);
USEFORM("BtnDlg.cpp", ToolBtnDlg);
USEFORM("CalcDlg.cpp", Calculator);
USEFORM("BakDlg.cpp", BackupDlg);
USEFORM("About.cpp", AboutBox);
USEFORM("AppDlg.cpp", AppListDlg);
USEFORM("AskRep.cpp", AskRepDlg);
USEFORM("ColDlg.cpp", ColorDlg);
USEFORM("ColPicker.cpp", ColorPicker);
USEFORM("CompDlg.cpp", FileCompDlg);
USEFORM("CmdListDlg.cpp", CmdFileListDlg);
USEFORM("ChInfFrm.cpp", CharInfoForm);
USEFORM("ChmodDlg.cpp", FtpChmodDlg);
USEFORM("ExpCsv.cpp", ExpCsvDlg);
USEFORM("HistFrm.cpp", HistForm);
USEFORM("GrepOptDlg.cpp", GrepExOptDlg);
USEFORM("HistDlg.cpp", DirHistoryDlg);
USEFORM("InspectFrm.cpp", InspectForm);
USEFORM("JoinDlg.cpp", JoinTextDlg);
USEFORM("JsonView.cpp", JsonViewer);
USEFORM("InpExDlg.cpp", InputExDlg);
USEFORM("InpCmds.cpp", InpCmdsDlg);
USEFORM("InpDir.cpp", InpDirDlg);
USEFORM("GraphFrm.cpp", GraphForm);
USEFORM("FindKey.cpp", FindKeyDlg);
USEFORM("FindTag.cpp", FindTagForm);
USEFORM("FindTxtDlg.cpp", FindTextDlg);
USEFORM("FindDlg.cpp", FindFileDlg);
USEFORM("ExTViewer.cpp", ExTxtViewer);
USEFORM("FileExtDlg.cpp", FileExtensionDlg);
USEFORM("FileInfDlg.cpp", FileInfoDlg);
USEFORM("GitTag.cpp", SetGitTagDlg);
USEFORM("GitView.cpp", GitViewer);
USEFORM("GitGrep.cpp", GitGrepForm);
USEFORM("FtpDlg.cpp", FtpConnectDlg);
USEFORM("FuncDlg.cpp", FuncListDlg);
USEFORM("GenInfDlg.cpp", GeneralInfoDlg);
//---------------------------------------------------------------------------
#include "Global.h"
#include "Splash.h"

typedef BOOL (WINAPI *FUNC_SetDisplayAutoRotationPreferences)(DWORD);

//---------------------------------------------------------------------------
int WINAPI _tWinMain(HINSTANCE, HINSTANCE, LPTSTR lpCmdLine, int)
{
	bool restart   = false;
	bool duplicate = false;
	bool not_act   = false;

	StartedCount = GetTickCount();

	ExePath = ReplaceStr(ExtractFilePath(Application->ExeName), L"\\.\\", L"\\");	//IDE実行時の対策

	//起動時オプションを取得
	auto opt_lst = std::make_unique<TStringList>();
	split_cmd_line(lpCmdLine, opt_lst.get());

	//INIファイル名の設定
	UnicodeString inam;
	for (int i=0; i<opt_lst->Count; i++) {
		UnicodeString lbuf = opt_lst->Strings[i];
		if (remove_top_s(lbuf, L"-I"))
			inam = to_absolute_name(exclude_quot(lbuf));
		if (StartsText(L"-XCalculator_CB", lbuf))
			not_act = true;
	}
	if (inam.IsEmpty()) inam = ChangeFileExt(Application->ExeName, L".INI");

	//二重起動が許可されているかをチェック
	try {
		auto ibuf = std::make_unique<TStringList>();
		ibuf->LoadFromFile(inam, TEncoding::UTF8);
		duplicate = equal_1(ibuf->Values[L"MultiInstance"]);
	}
	catch (...) {
		;
	}

	//ミューテックスにより二重起動をチェック
	HANDLE hMutex = ::CreateMutex(NULL, TRUE, L"NyanFi_is_running");
	if (!hMutex) return 1;
	DWORD mutex_error = GetLastError();
	bool mutex_owned = (mutex_error!=ERROR_ALREADY_EXISTS);
	if (mutex_error==ERROR_ALREADY_EXISTS) {
		//既存有り
		HWND hPrimeWnd = get_PrimNyanWnd();
		if (hPrimeWnd) {
			IsPrimary = false;
			int cmdlen = lstrlen(lpCmdLine);
			if ((cmdlen>0 || !duplicate) && !not_act) {
				HWND hApp = ::GetWindow(hPrimeWnd, GW_OWNER);
				if (::IsIconic(hApp)) ::SendMessage(hApp, WM_SYSCOMMAND, SC_RESTORE, 0);
				if (::IsIconic(hPrimeWnd)) ::SendMessage(hPrimeWnd, WM_SYSCOMMAND, SC_RESTORE, 0);
				::SetForegroundWindow(hPrimeWnd);
			}
			//コマンドラインの内容を送る
			if (cmdlen>0) {
				COPYDATASTRUCT cd;
				cd.dwData = 1;
				cd.cbData = sizeof(_TCHAR) * (cmdlen + 1);
				cd.lpData = lpCmdLine;
				::SendMessage(hPrimeWnd, WM_COPYDATA, 0, (LPARAM)&cd);
				duplicate = false;
				for (int i=0; i<opt_lst->Count && !restart; i++)
					restart = SameText(opt_lst->Strings[i], L"-Q");	//-Q or -q
			}
		}

		if (!restart && !duplicate) {	//再起動で無い場合二重起動せずに終了
			::CloseHandle(hMutex);
			return 0;
		}
	}

	//再起動のために既存の終了を待つ(最大20秒)
	if (restart) {
		bool ok = false;
		for (int i=0; i<200 && !ok; i++) {
			DWORD wait_result = ::WaitForSingleObject(hMutex, 100);
			ok = (wait_result==WAIT_OBJECT_0 || wait_result==WAIT_ABANDONED);
		}
		if (!ok) {	//既存が終了されないので終了
			::CloseHandle(hMutex);
			return 0;
		}
		mutex_owned = true;
		IsPrimary = true;
	}

	HRESULT co_result = ::CoInitialize(NULL);
	bool com_initialized = SUCCEEDED(co_result);

	try {
		TScreenCursorGuard cursor_guard;
		Screen->Cursor = crHourGlass;
		Application->Initialize();
		Application->MainFormOnTaskBar = true;

		//ランドスケープモードに固定
		FUNC_SetDisplayAutoRotationPreferences lpfSetDisplayAutoRotationPreferences
			= (FUNC_SetDisplayAutoRotationPreferences)::GetProcAddress(
				::GetModuleHandle(L"user32.dll"), "SetDisplayAutoRotationPreferences");
		if (lpfSetDisplayAutoRotationPreferences) {
			lpfSetDisplayAutoRotationPreferences(
				ORIENTATION_PREFERENCE_LANDSCAPE | ORIENTATION_PREFERENCE_LANDSCAPE_FLIPPED);
		}

		//INIファイルの初期化
		IniFile = new UsrIniFile(inam);
		TStyleManager::TrySetStyle(IniFile->ReadStrGen(L"VclSytle", L"Windows"));
		VclStyle = TStyleManager::ActiveStyle->Name;

		//スプラッシュ表示
		if (IniFile->ReadBoolGen(L"ShowSplash")) {
			SplashForm = new TSplashForm(Application);
			//バージョン
			unsigned mj, mi, bl;
			if (GetProductVersion(Application->ExeName, mj, mi, bl)) {
				SplashForm->VerLabel->Caption =
					UnicodeString().sprintf(L"V%.2f (%s)", (mj*100 + mi*10 + bl)/100.0, L"x64 VCL Style 試験版");
				SplashForm->Show();
				SplashForm->SetMsgLabel(L"初期化中...");
			}
		}

		Application->Title = get_NewTitle(IsPrimary);
		Application->CreateForm(__classid(TUserModule), &UserModule);
		Application->CreateForm(__classid(TNyanFiForm), &NyanFiForm);
		Application->CreateForm(__classid(TBitmapForm), &BitmapForm);
		Application->CreateForm(__classid(TCharInfoForm), &CharInfoForm);
		Application->CreateForm(__classid(TCmdFileListDlg), &CmdFileListDlg);
		Application->CreateForm(__classid(TColorPicker), &ColorPicker);
		Application->CreateForm(__classid(TCsvRecForm), &CsvRecForm);
		Application->CreateForm(__classid(TEditHistoryDlg), &EditHistoryDlg);
		Application->CreateForm(__classid(TFileInfoDlg), &FileInfoDlg);
		Application->CreateForm(__classid(TFindTextDlg), &FindTextDlg);
		Application->CreateForm(__classid(TFuncListDlg), &FuncListDlg);
		Application->CreateForm(__classid(TGeneralInfoDlg), &GeneralInfoDlg);
		Application->CreateForm(__classid(TSubViewer), &SubViewer);
		Application->CreateForm(__classid(THistForm), &HistForm);
		Application->CreateForm(__classid(TInpCmdsDlg), &InpCmdsDlg);
		Application->CreateForm(__classid(TInputExDlg), &InputExDlg);
		Application->CreateForm(__classid(TInspectForm), &InspectForm);
		Application->CreateForm(__classid(TKeyListDlg), &KeyListDlg);
		Application->CreateForm(__classid(TLoupeForm), &LoupeForm);
		Application->CreateForm(__classid(TModalScrForm), &ModalScrForm);
		Application->CreateForm(__classid(TSameNameDlg), &SameNameDlg);
		Application->CreateForm(__classid(TInpDirDlg), &InpDirDlg);
		Application->CreateForm(__classid(TGraphForm), &GraphForm);
		Application->CreateForm(__classid(TNetShareDlg), &NetShareDlg);
		cursor_guard.Restore();
		Application->Run();
	}
	catch (Exception &exception) {
		Application->ShowException(&exception);
	}
	catch (...) {
		try {
			throw Exception(L"");
		}
		catch (Exception &exception) {
			Application->ShowException(&exception);
		}
	}

	if (com_initialized) ::CoUninitialize();
	if (mutex_owned) ::ReleaseMutex(hMutex);
	::CloseHandle(hMutex);

	//再起動用バッチファイルを起動
	if (!RstBatName.IsEmpty()) {
		if (!Execute_ex(RstBatName, EmptyStr, ExtractFilePath(Application->ExeName), L"H")) {
			msgbox_ERR(L"バッチファイルの起動に失敗しました。");
		}
	}

	return 0;
}
//---------------------------------------------------------------------------
