//----------------------------------------------------------------------//
// メッセージ															//
//																		//
//----------------------------------------------------------------------//
#include "usr_str.h"
#include "usr_msg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
//メッセージ文字列の取得
//---------------------------------------------------------------------------
UnicodeString LoadUsrMsg(int id, UnicodeString s)
{
	static const std::unique_ptr<TStringList> msg_lst = [] {
		auto list = std::make_unique<TStringList>();
		list->Text =
		L"1001=%sが見つかりません。\n"							//USTR_NotFound
		L"1002=%sこの操作には対応していません。\n"				//USTR_OpeNotSuported
		L"1003=この操作はできません。\n"						//USTR_CantOperate
		L"1004=対応していない形式です。\n"						//USTR_FmtNotSuported
		L"1005=一時解凍に失敗しました。\n"						//USTR_FaildTmpUnpack
		L"1006=移動先が同じです。\n"							//USTR_SameMoveDest
		L"1007=コピー先が同じです。\n"							//USTR_SameCopyDest
		L"1008=ディレクトリが含まれています。\n"				//USTR_IncludeDir
		L"1009=ディレクトリにアクセスできません。\n"			//USTR_CantAccessDir
		L"1010=不正な日付または時刻です。\n"					//USTR_IllegalDate
		L"1011=不正な指定です。\n"								//USTR_IllegalParam
		L"1012=不正な形式です。\n"								//USTR_IllegalFormat
		L"1013=不正なアドレスです\n"							//USTR_IllegalAddress
		L"1014=起動に失敗しました。\n"							//USTR_FaildExec
		L"1015=処理に失敗しました。\n"							//USTR_FaildProc
		L"1016=読み込みに失敗しました。\n"						//USTR_FaildLoad
		L"1017=%sの保存に失敗しました。\n"						//USTR_FaildSave
		L"1018=削除に失敗しました。\n"							//USTR_FaildDelete
		L"1019=コピーに失敗しました。\n"						//USTR_FaildCopy
		L"1020=メニューが実行できません。\n"					//USTR_FaildMenu
		L"1021=中断しました。\n"								//USTR_Canceled
		L"1022=ワークリストを開けません。\n"					//USTR_WlistCantOpen
		L"1023=処理中にこの操作はできません。\n"				//USTR_ProcBusy
		L"1024=対象がありません。\n"							//USTR_NoObject
		L"1025=正規表現に誤りがあります。\n"					//USTR_IllegalRegEx
		L"1026=書式文字列の入力\n"								//USTR_InputFmtStr
		L"1027=すでに登録されています。\n"						//USTR_Registered
		L"1028=　検索中...／　ESCキーで中断します。\n"			//USTR_SearchingESC
		L"1029=　計算中...／　ESCキーで中断します。\n"			//USTR_CalculatingESC
		L"1030=　処理中...／　ESCキーで中断します。\n"			//USTR_ProcessingESC
		L"1031=　処理中...／　しばらくお持ちください。\n"		//USTR_WaitForReady
		L"1032=レスポンスファイルの作成に失敗しました。\n"		//USTR_FaildListFile
		L"1033=一時ディレクトリが作成できません。\n"			//USTR_CantMakeTmpDir
		L"1034=不正な構文です。\n"								//USTR_SyntaxError
		L"1035=対応する制御文が見つかりません。\n"				//USTR_BadStatmet
		L"1036=パラメータが指定されていません。\n"				//USTR_NoParameter
		L"1037=アプリケーションが見つかりません。\n"			//USTR_AppNotFound
		L"1038=画像の準備ができていません。\n"					//USTR_ImgNotReady
		L"1039=ファイルを開けません。\n"						//USTR_FileNotOpen
		L"1040=ディレクトリが見つかりません。\n"				//USTR_DirNotFound
		L"1041=無効なコマンドです。\n"							//USTR_InvalidCmd
		L"1042=. で区切って複数指定可能\n"						//USTR_HintMltFExt
		L"1043=; で区切って複数指定可能\n"						//USTR_HintMltSepSC
		L"1044=対応するエディタがありません\n"					//USTR_NoEditor
		L"1045=再生できません。\n"								//USTR_CantPlay
		L"1046=%sに名前を付けて保存\n"							//USTR_SaveAs
		L"1047=ディレクトリ[%s]が作成できません。\n"			//USTR_CantCreDir
		L"1048=%sをコピーしますか?\n"							//USTR_CopyQ
		L"1049=%sを削除しますか?\n"								//USTR_DeleteQ
		L"1050=%sを完全削除しますか?\n"							//USTR_CompDeleteQ
		L"1051=%sの履歴をすべて削除しますか?\n"					//USTR_DelHistoryQ
		L"1052=すべての場所のすべてのマークを解除しますか?\n"	//USTR_ClrAllMarkQ
		L"1053=コマンドを中断しますか?\n"						//USTR_CancelCmdQ
		L"1054=アーカイブを開けません。\n"						//USTR_ArcNotOpen
		L"1055=テキストファイルではありません。\n"				//USTR_NotText
		L"1056=%sを抽出しますか?\n"								//USTR_Extract
		L"1057=%s情報が取得できません。\n"						//USTR_CantGetInfo
		L"1058=名前が重複しています。\n"						//USTR_DuplicateName
		L"1059=上書きしてもよいですか?\n"						//USTR_OverwriteQ
		L"1060=%sをアップロードしますか?\n"						//USTR_UploadQ
		L"1061=%sをダウンロードしますか?\n"						//USTR_DownloadQ
		L"1062=削除開始  %s\n"									//USTR_BeginDelete
		L"1063=同名ファイルの処理 <%s>\n"						//USTR_SameName
		L"1064=名前の変更\n"									//USTR_Rename
		L"1065=ディレクトリ属性の異なる同名対象が存在します。\n"	//USTR_NgSameName
		L"1066=不正な日付条件です。\n"							//USTR_IllegalDtCond
		L"1067=選択マスク中のワークリストは変更できません。\n"	//USTR_WorkFiltered
		L"1068=左右が同一ディレクトリです。\n"					//USTR_SameDirLR
		L"1069=Gitの作業ディレクトリではありません。\n"			//USTR_NotRepository
		L"1070=設定パネルを隠す\n"								//USTR_HideOptPanel
		L"1071=設定パネルを表示\n"								//USTR_ShowOptPanel
		L"1072=%s コマンドで変更可能\n"							//USTR_HintOptCmd
		L"1073=サウンド識別子でも可\n"							//USTR_HintSndID

		L"1100=選択項目\n"										//USTR_SelectedItem
		L"1101=一覧\n"											//USTR_List
			L"1102=アップロード\n"									//USTR_Upload
			L"1103=ダウンロード\n";									//USTR_Download
		return list;
	}();

	UnicodeString ret_str = ReplaceStr(msg_lst->Values[IntToStr(id)], L"／", L"\r\n");
	if (s.IsEmpty()) {
		int pos;
		while ((pos = ret_str.Pos(L"%s"))>0) {
			ret_str.Delete(pos, 2);
			if (pos<=ret_str.Length() && (ret_str[pos]==L'\u306e' || ret_str[pos]==L'\u3092' ||
				ret_str[pos]==L'\u304c' || ret_str[pos]==L'\u306b')) ret_str.Delete(pos, 1);
		}
	}
	else {
		ret_str = ReplaceStr(ret_str, L"%s", s);
	}
	return ret_str;
}
//---------------------------------------------------------------------------
UnicodeString LoadUsrMsg(int id, const _TCHAR *s)
{
	return LoadUsrMsg(id, s? UnicodeString(s) : EmptyStr);
}
//---------------------------------------------------------------------------
UnicodeString LoadUsrMsg(int id, int id_s)
{
	return LoadUsrMsg(id, LoadUsrMsg(id_s));
}

//---------------------------------------------------------------------------
//ユーザ定義メッセージの EAbort を送出
//---------------------------------------------------------------------------
void UserAbort(unsigned id)
{
	throw EAbort(LoadUsrMsg(id));
}

//---------------------------------------------------------------------------
void SysErrAbort(unsigned id)
{
	throw EAbort(SysErrorMessage(id));
}
//---------------------------------------------------------------------------
void LastErrAbort()
{
	throw EAbort(SysErrorMessage(GetLastError()));
}
//---------------------------------------------------------------------------
void TextAbort(const _TCHAR *msg)
{
	throw EAbort(msg? UnicodeString(msg) : EmptyStr);
}
//---------------------------------------------------------------------------
void SkipAbort()
{
	throw EAbort(L"SKIP");
}
//---------------------------------------------------------------------------
void CancelAbort()
{
	throw EAbort(L"CANCELED");
}
//---------------------------------------------------------------------------
void EmptyAbort()
{
	throw EAbort(EmptyStr);
}

//---------------------------------------------------------------------------
//確認メッセージ
//---------------------------------------------------------------------------
bool SureCopy;
bool SureMove;
bool SureDelete;
bool SureUnPack;
bool SureExec;
bool SureOther;
bool SureExit;
bool SureCmpDel;
bool SureWorkList;

//---------------------------------------------------------------------------
bool SureCancel;
bool SureDefNo;
bool SureAdjPos;
bool MsgPosCenter = false;

//---------------------------------------------------------------------------
namespace {

/** @brief 一時的に変更したメッセージ表示位置設定を復元 */
class MsgPosCenterGuard
{
private:
	bool OldValue;

	MsgPosCenterGuard(const MsgPosCenterGuard&) = delete;
	MsgPosCenterGuard& operator=(const MsgPosCenterGuard&) = delete;

public:
	explicit MsgPosCenterGuard(bool value) : OldValue(MsgPosCenter)
	{
		MsgPosCenter = value;
	}

	~MsgPosCenterGuard()
	{
		MsgPosCenter = OldValue;
	}
};

} // namespace

//---------------------------------------------------------------------------
//エラーメッセージ
//---------------------------------------------------------------------------
void msgbox_ERR(UnicodeString msg)
{
	if (msg.IsEmpty()) return;

	Screen->MessageFont->Assign(Application->DefaultFont);
	auto MsgDlg = std::unique_ptr<TForm>(CreateMessageDialog(msg, mtError, TMsgDlgButtons() << mbOK, mbOK));
	MsgDlg->ShowModal();
}
//---------------------------------------------------------------------------
void msgbox_ERR(unsigned id)
{
	msgbox_ERR(LoadUsrMsg(id));
}

//---------------------------------------------------------------------------
//警告メッセージ
//---------------------------------------------------------------------------
void msgbox_WARN(UnicodeString msg)
{
	if (msg.IsEmpty()) return;

	Screen->MessageFont->Assign(Application->DefaultFont);
	auto MsgDlg = std::unique_ptr<TForm>(CreateMessageDialog(msg, mtWarning, TMsgDlgButtons() << mbOK, mbOK));
	MsgDlg->ShowModal();
}
//---------------------------------------------------------------------------
void msgbox_WARN(unsigned id)
{
	msgbox_WARN(LoadUsrMsg(id));
}

//---------------------------------------------------------------------------
//確認メッセージ
//---------------------------------------------------------------------------
void msgbox_OK(UnicodeString msg, UnicodeString tit)
{
	Screen->MessageFont->Assign(Application->DefaultFont);
	auto MsgDlg = std::unique_ptr<TForm>(CreateMessageDialog(msg, mtConfirmation, TMsgDlgButtons() << mbOK, mbOK));
	if (!tit.IsEmpty()) MsgDlg->Caption = tit;
	MsgDlg->ShowModal();
}
//---------------------------------------------------------------------------
bool msgbox_Y_N(UnicodeString msg, UnicodeString tit)
{
	Screen->MessageFont->Assign(Application->DefaultFont);
	TMsgDlgButtons opt = TMsgDlgButtons() << mbYes << mbNo;
	auto MsgDlg = std::unique_ptr<TForm>(CreateMessageDialog(msg, mtConfirmation, opt, SureDefNo? mbNo : mbYes));
	if (!tit.IsEmpty()) MsgDlg->Caption = tit;
	int res = MsgDlg->ShowModal();
	return (res==mrYes);
}
//---------------------------------------------------------------------------
TModalResult msgbox_Y_N_C(UnicodeString msg, UnicodeString tit)
{
	Screen->MessageFont->Assign(Application->DefaultFont);
	TMsgDlgButtons opt = TMsgDlgButtons() << mbYes << mbNo << mbCancel;
	auto MsgDlg = std::unique_ptr<TForm>(CreateMessageDialog(msg, mtConfirmation, opt, SureDefNo? mbNo : mbYes));
	if (!tit.IsEmpty()) MsgDlg->Caption = tit;
	TModalResult res = MsgDlg->ShowModal();
	return res;
}
//---------------------------------------------------------------------------
TModalResult msgbox_Retry(UnicodeString msg, UnicodeString tit)
{
	Screen->MessageFont->Assign(Application->DefaultFont);
	TMsgDlgButtons opt = TMsgDlgButtons() << mbRetry  << mbCancel;
	auto MsgDlg = std::unique_ptr<TForm>(CreateMessageDialog(msg, mtError, opt, mbRetry));
	if (!tit.IsEmpty()) MsgDlg->Caption = tit;
	TModalResult res = MsgDlg->ShowModal();
	return res;
}

//---------------------------------------------------------------------------
bool msgbox_Sure(UnicodeString msg, bool ask, bool center)
{
	if (!ask) return true;

	Screen->MessageFont->Assign(Application->DefaultFont);
	TMsgDlgButtons opt = TMsgDlgButtons() << mbYes << mbNo;
	if (SureCancel) opt << mbCancel;
	auto MsgDlg = std::unique_ptr<TForm>(CreateMessageDialog(msg, mtConfirmation, opt, SureDefNo? mbNo : mbYes));

	MsgPosCenterGuard center_guard(center);
	int res = MsgDlg->ShowModal();

	return (res==mrYes);
}
//---------------------------------------------------------------------------
bool msgbox_Sure(const _TCHAR *msg, bool ask, bool center)
{
	return msgbox_Sure(msg? UnicodeString(msg) : EmptyStr, ask, center);
}
//---------------------------------------------------------------------------
bool msgbox_Sure(unsigned id, bool ask, bool center)
{
	return msgbox_Sure(LoadUsrMsg(id), ask, center);
}

//---------------------------------------------------------------------------
//「すべてに適用」チェックボックス付き確認メッセージ
//---------------------------------------------------------------------------
int msgbox_SureAll(UnicodeString msg, bool &app_chk, bool center)
{
	Screen->MessageFont->Assign(Application->DefaultFont);
	auto MsgDlg = std::unique_ptr<TForm>(CreateMessageDialog(msg, mtConfirmation,
						TMsgDlgButtons() << mbYes << mbNo << mbCancel,
						SureDefNo? mbNo : mbYes));

	//「すべてに適用」チェックボックスを追加
	TCheckBox *cp = new TCheckBox(MsgDlg.get());
	MsgDlg->ClientHeight = MsgDlg->ClientHeight + cp->Height + 12;

	cp->Caption = L"すべてに適用(&A)";
	cp->Parent	= MsgDlg.get();
	cp->Left	= 20;
	cp->Top		= MsgDlg->ClientHeight - cp->Height - 12;
	cp->Width	= MsgDlg->ClientWidth - cp->Left;

	MsgPosCenterGuard center_guard(center);
	int res = MsgDlg->ShowModal();

	app_chk = cp->Checked;

	return res;
}
//---------------------------------------------------------------------------
