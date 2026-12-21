//----------------------------------------------------------------------//
//コマンド一覧															//
//																		//
//----------------------------------------------------------------------//
#include "usr_file_ex.h"
#include "usr_tag.h"
#include "usr_cmdlist.h"

//---------------------------------------------------------------------------
UnicodeString ScrModeIdStr = L"FSVIL";

namespace {
class ReadLockGuard
{
private:
	TMultiReadExclusiveWriteSynchronizer *Lock;

public:
	explicit ReadLockGuard(TMultiReadExclusiveWriteSynchronizer *lock) : Lock(lock)
	{
		if (Lock) Lock->BeginRead();
	}

	~ReadLockGuard()
	{
		if (Lock) Lock->EndRead();
	}

	ReadLockGuard(const ReadLockGuard&) = delete;
	ReadLockGuard& operator=(const ReadLockGuard&) = delete;
};
}

//---------------------------------------------------------------------------
//コマンド一覧リストを設定
//---------------------------------------------------------------------------
void set_CmdList(
	TStringList *c_list,	//[o] コマンド名=説明
	TStringList *s_list)	//[o] 識別文字:コマンド名=説明
{
	if (!c_list || !s_list) return;

	c_list->BeginUpdate();
	try {
	c_list->Text =
		L"F:AboutNyanFi=バージョン情報\n"
		L"F:AddTab=タブを追加\n"
		L"F:BackDirHist=ディレクトリ履歴を戻る\n"
		L"F:Backup=反対パスにバックアップ\n"
		L"F:BgImgMode=背景画像の表示モード設定\n"
		L"F:BorderCenter=ファイルリストの境界を中央に\n"
		L"F:BorderLeft=ファイルリストの境界を左に移動\n"
		L"F:BorderRight=ファイルリストの境界を右に移動\n"
		L"F:CalcDirSize=ディレクトリ容量を計算\n"
		L"F:CalcDirSizeAll=全ディレクトリの容量を計算\n"
		L"F:CalendarPreview=今日を基準にしたカレンダーをプレビューに表示\n"
		L"F:ChangeDir=ディレクトリを変更\n"
		L"F:ChangeDrive=ドライブの変更\n"
		L"F:ChangeOppDir=反対側のディレクトリを変更\n"
		L"F:ChangeOppRegDir=反対側で登録ディレクトリを開く\n"
		L"F:ChangeRegDir=登録ディレクトリを開く\n"
		L"F:CheckUpdate=更新の確認\n"
		L"F:ClearMask=選択マスク/パスマスクを解除\n"
		L"F:Clone=反対パスにクローン作成\n"
		L"F:CloneToCurr=カレントにクローン作成\n"
		L"F:CommandPrompt=コマンドプロンプト\n"
		L"F:CompareDlg=同名ファイルの比較ダイアログ\n"
		L"F:CompareHash=ハッシュ値の比較\n"
		L"F:CompleteDelete=完全削除\n"
		L"F:CompressDir=ディレクトリのNTFS圧縮\n"
		L"F:ContextMenu=コンテキストメニューを表示\n"
		L"F:ConvertDoc2Txt=バイナリ文書→テキスト変換\n"
		L"F:ConvertHtm2Txt=HTML→テキスト変換\n"
		L"F:ConvertImage=画像ファイルの変換\n"
		L"F:ConvertTextEnc=文字コードの変換\n"
		L"F:Copy=コピー\n"
		L"F:CopyCmdName=コマンド名をクリップボードにコピー\n"
		L"F:CopyDir=ディレクトリ構造のコピー\n"
		L"F:CopyFileName=ファイル名をクリップボードにコピー\n"
		L"F:CopyTo=指定ディレクトリにコピー\n"
		L"F:CopyToClip=クリップボードにコピー\n"
		L"F:CountLines=テキストファイルの行数をカウント\n"
		L"F:CreateDir=ディレクトリの作成\n"
		L"F:CreateDirsDlg=ディレクトリ一括作成ダイアログ\n"
		L"F:CreateHardLink=ハードリンクの作成\n"
		L"F:CreateJunction=ジャンクションの作成\n"
		L"F:CreateShortcut=ショートカットの作成\n"
		L"F:CreateSymLink=シンボリックリンクの作成\n"
		L"F:CreateTestFile=テストファイルの作成\n"
		L"F:CsrDirToOpp=カーソル位置のディレクトリを反対側に開く\n"
		L"F:CurrFromOpp=カレントパスを反対パスに\n"
		L"F:CurrToOpp=反対パスをカレントパスに\n"
		L"F:CursorEnd=カーソルを最下行に移動\n"
		L"F:CursorEndSel=選択しながらカーソルを最下行に移動\n"
		L"F:CursorTop=カーソルを最上行に移動\n"
		L"F:CursorTopSel=選択しながらカーソルを最上行に移動\n"
		L"F:CutToClip=クリップボードに切り取り\n"
		L"F:DateSelect=指定した日付条件に合うファイルを選択\n"
		L"F:DeleteADS=ファイルの代替データストリームを削除\n"
		L"F:DelJpgExif=Exif情報の削除\n"
		L"F:DelSelMask=選択マスクから項目を削除\n"
		L"F:DelTab=タブを削除\n"
		L"F:DiffDir=ディレクトリの比較\n"
		L"F:DirHistory=ディレクトリ履歴\n"
		L"F:DirStack=ディレクトリ・スタック\n"
		L"F:DistributionDlg=振り分けダイアログ\n"
		L"F:DotNyanDlg=.nyanfi ファイルの設定\n"
		L"F:DriveList=ドライブ一覧\n"
		L"F:DriveGraph=ドライブ使用率推移\n"
		L"F:EditIniFile=INIファイルの編集\n"
		L"F:Eject=CD/DVDドライブのトレイを開く\n"
		L"F:EjectDrive=ドライブの取り外し\n"
		L"F:EmptyTrash=ごみ箱を空にする\n"
		L"F:EqualListWidth=左右のリスト幅を均等に\n"
		L"F:ExeCommandLine=コマンドラインの実行\n"
		L"F:ExeExtMenu=追加メニューの実行\n"
		L"F:ExeExtTool=外部ツールの実行\n"
		L"F:Exit=NyanFiの終了\n"
		L"F:ExitDupl=二重起動されたNyanFiを終了\n"
		L"F:ExPopupMenu=拡張ポップアップメニュー\n"
		L"F:ExtractChmSrc=CHMからソースを抽出\n"
		L"F:ExtractGifBmp=アニメGIFからビットマップを抽出\n"
		L"F:ExtractIcon=アイコンを抽出\n"
		L"F:ExtractImage=埋め込み画像を抽出\n"
		L"F:ExtractMp3Img=MP3の埋め込み画像を抽出\n"
		L"F:FileExtList=拡張子別一覧\n"
		L"F:FileListOnly=ファイルリストのみを表示\n"
		L"F:FileRun=ファイル名を指定して実行\n"
		L"F:Filter=ファイルリストの絞り込み\n"
		L"F:FindDuplDlg=重複ファイルの検索ダイアログ\n"
		L"F:FindDirDlg=ディレクトリ名検索ダイアログ\n"
		L"F:FindFileDirDlg=ファイル/ディレクトリ名検索ダイアログ\n"
		L"F:FindFileDlg=ファイル名検索ダイアログ\n"
		L"F:FindFolderIcon=フォルダアイコン検索\n"
		L"F:FindHardLink=ハードリンクを列挙\n"
		L"F:FindMark=栞マーク項目を検索\n"
		L"F:FindTag=タグ検索\n"
		L"F:FixTabPath=タブ変更に対してカレントパスを一時固定/解除\n"
		L"F:FTPChmod=パーミッションの設定\n"
		L"F:FTPConnect=FTPホストに接続\n"
		L"F:FTPDisconnect=FTPホストから切断\n"
		L"F:ForwardDirHist=ディレクトリ履歴を進む\n"
		L"F:GetHash=ファイルのハッシュ値を取得\n"
		L"F:GitDiff=カーソル位置ファイルの差分を表示\n"
		L"F:GitGrep=Git GREP を開く\n"
		L"F:GitViewer=Gitビューア\n"
		L"F:HideSizeTime=サイズと更新日時を隠す\n"
		L"F:ImageViewer=イメージビューアで開く\n"
		L"F:InputDir=入力したディレクトリに変更\n"
		L"F:InputPathMask=パスマスクを入力\n"
		L"F:InsSeparator=ワークリストにセパレータを挿入\n"
		L"F:ItemTmpDown=項目を一時的に1つ下に移動\n"
		L"F:ItemTmpMove=選択項目を一時的にカーソル位置に移動\n"
		L"F:ItemTmpUp=項目を一時的に1つ上に移動\n"
		L"F:JoinText=テキストファイルの結合\n"
		L"F:JsonViewer=JSONビューア\n"
		L"F:JumpTo=指定したファイル位置へ\n"
		L"F:Library=ライブラリへ\n"
		L"F:LinkToOpp=リンク先を反対側に開く\n"
		L"F:ListArchive=アーカイブの内容一覧\n"
		L"F:ListClipboard=クリップボードを一覧で表示\n"
		L"F:ListDuration=ファイル再生時間の一覧\n"
		L"F:ListExpFunc=エクスポート関数一覧\n"
		L"F:ListFileName=ファイル名を一覧で表示\n"
		L"F:ListNyanFi=NyanFi についての情報をログに表示\n"
		L"F:ListText=テキストファイルを一覧で表示\n"
		L"F:ListTail=テキストファイルの末尾を一覧で表示\n"
		L"F:ListTree=ディレクトリ構造のツリー表示\n"
		L"F:LoadResultList=結果リストをファイルから読み込む\n"
		L"F:LoadFindSet=検索設定をファイルから読み込む\n"
		L"F:LoadTabGroup=タブグループをファイルから読み込む\n"
		L"F:LockComputer=コンピュータのロック\n"
		L"F:LockKeyMouse=キーボード/マウスのロック\n"
		L"F:LockTextPreview=テキストプレビューのロック/解除\n"
		L"F:LogFileInfo=ファイル情報をログに出力\n"
		L"F:MarkMask=栞マーク項目だけを残して他を隠す\n"
		L"F:MaskFind=指定マスクにマッチする項目を検索\n"
		L"F:MatchSelect=指定文字列を含むファイルを選択\n"
		L"F:MonitorOff=ディスプレイの電源を切る\n"
		L"F:Move=移動\n"
		L"F:MoveTab=タブの位置を移動\n"
		L"F:MoveTo=指定ディレクトリへ移動\n"
		L"F:MuteVolume=音量ミュート\n"
		L"F:NameFromClip=ファイル名をクリップボードの内容に\n"
		L"F:NameToLower=ファイル名の小文字化\n"
		L"F:NameToUpper=ファイル名の大文字化\n"
		L"F:NetConnect=ネットワークドライブの割り当て\n"
		L"F:NetDisconnect=ネットワークドライブの切断\n"
		L"F:NewFile=新規ファイルの作成\n"
		L"F:NewTextFile=新規テキストファイルの作成\n"
		L"F:NextDrive=次のドライブへ\n"
		L"F:NextSelItem=次の選択項目にカーソル移動\n"
		L"F:NextTab=次のタブへ\n"
		L"F:OpenADS=代替データストリームを仮想リストとして開く\n"
		L"F:OpenByExp=エクスプローラで開く\n"
		L"F:OpenCtrlPanel=コントロールパネルを開く\n"
		L"F:OpenGitURL=リモートリポジトリURLを開く\n"
		L"F:OpenStandard=標準の Enter キー動作\n"
		L"F:OpenTrash=ごみ箱を開く\n"
		L"F:Pack=反対パスにアーカイブ作成\n"
		L"F:PackToCurr=カレントパスにアーカイブ作成\n"
		L"F:Paste=貼り付け\n"
		L"F:PathMaskDlg=パスマスクダイアログ\n"
		L"F:PlayList=プレイリストを作って再生\n"
		L"F:PopDir=ディレクトリをポップ\n"
		L"F:PopupTab=タブ選択メニューを表示\n"
		L"F:PowerOff=Windowsを終了\n"
		L"F:PowerShell=PowerShell を起動\n"
		L"F:PrevDrive=前のドライブへ\n"
		L"F:PrevSelItem=前の選択項目にカーソル移動\n"
		L"F:PrevTab=前のタブへ\n"
		L"F:PushDir=ディレクトリをプッシュ\n"
		L"F:Reboot=Windowsを再起動\n"
		L"F:RecentList=最近使ったファイル一覧\n"
		L"F:RegDirDlg=登録ディレクトリダイアログ\n"
		L"F:RegDirPopup=登録ディレクトリ・ポップアップメニュー\n"
		L"F:RegSyncDlg=同期コピーの設定\n"
		L"F:ReloadList=ファイルリストを最新の情報に更新\n"
		L"F:RenameDlg=名前等の変更\n"
		L"F:RepositoryList=リポジトリ一覧\n"
		L"F:Restart=NyanFiの再起動\n"
		L"F:ReturnList=ファイルリスト表示に戻る\n"
		L"F:SaveAsResultList=結果リストに名前を付けて保存\n"
		L"F:SaveAsFindSet=検索設定に名前を付けて保存\n"
		L"F:SaveAsTabGroup=タブグループに名前を付けて保存\n"
		L"F:SaveTabGroup=タブグループを上書き保存\n"
		L"F:ScrollDownLog=ログを下にスクロール\n"
		L"F:ScrollDownText=テキストプレビューを下にスクロール\n"
		L"F:ScrollUpLog=ログを上にスクロール\n"
		L"F:ScrollUpText=テキストプレビューを上にスクロール\n"
		L"F:SelAllItem=すべての項目を選択/解除\n"
		L"F:SelByList=リストによって項目を選択\n"
		L"F:SelectUp=選択/解除後、カーソルを上に移動\n"
		L"F:SelEmptyDir=空のディレクトリだけを選択\n"
		L"F:SelGitChanged=Git作業ディレクトリで変更ファイルを選択\n"
		L"F:SelMask=選択中の項目だけを残して他を隠す\n"
		L"F:SelOnlyCur=カレント側だけにあるファイルを選択\n"
		L"F:SelReverseAll=すべての項目の選択状態を反転\n"
		L"F:SelSameDir=結果リストで同じディレクトリの項目を選択\n"
		L"F:SetAlias=ワークリストの項目にエイリアスを設定\n"
		L"F:SetArcTime=アーカイブのタイムスタンプを最新に合わせる\n"
		L"F:SetDirTime=ディレクトリのタイムスタンプを最新に合わせる\n"
		L"F:SetExifTime=タイムスタンプをExif撮影日時に設定\n"
		L"F:SetFolderIcon=フォルダアイコンの設定\n"
		L"F:SetPathMask=パスマスクを設定\n"
		L"F:SetSttBarFmt=ステータスバー書式を設定\n"
		L"F:SetSubSize=サブウィンドウのサイズを設定\n"
		L"F:ShareList=共有フォルダ一覧\n"
		L"F:ShowByteSize=ファイルサイズをバイト単位で表示\n"
		L"F:ShowHideAtr=隠しファイルを表示\n"
		L"F:ShowIcon=アイコンの表示\n"
		L"F:ShowLogWin=ログウィンドウーの表示\n"
		L"F:MoonPreview=現在の月の形、月齢、輝面比をプレビューに表示\n"
		L"F:ShowPreview=イメージプレビューの表示\n"
		L"F:ShowProperty=ファイル情報の表示\n"
		L"F:ShowSystemAtr=システムファイルを表示\n"
		L"F:ShowTabBar=タブバーの表示\n"
		L"F:SimilarSort=名前の類似性によるソート\n"
		L"F:SoloTab=他のタブをすべて削除\n"
		L"F:SpecialDirList=特殊フォルダ一覧\n"
		L"F:SubDirList=サブディレクトリ一覧\n"
		L"F:SwapLR=左右のファイルリストを入れ替える\n"
		L"F:SwapName=名前を入れ替える\n"
		L"F:SyncLR=左右ディレクトリの同期変更を有効/解除\n"
		L"F:TabDlg=タブの設定ダイアログ\n"
		L"F:TabHome=タブのホームへ\n"
		L"F:TestArchive=アーカイブの正当性を検査\n"
		L"F:TextViewer=テキストビューアで開く\n"
		L"F:ToExViewer=別ウィンドウのテキストビューアへ\n"
		L"F:ToLog=ログウィンドウへ\n"
		L"F:ToNextOnRight=右ファイルリストで次のNyanFiへ\n"
		L"F:ToOpposite=反対側のファイルリストへ\n"
		L"F:ToOppSameItem=カーソル位置と同名の反対側項目へ\n"
		L"F:ToOppSameHash=カーソル位置と同ハッシュ値の反対側項目へ\n"
		L"F:ToParent=親ディレクトリへ\n"
		L"F:ToParentOnLeft=左ファイルリストで親ディレクトリへ\n"
		L"F:ToParentOnRight=右ファイルリストで親ディレクトリへ\n"
		L"F:ToPrevOnLeft=左ファイルリストで前のNyanFiへ\n"
		L"F:ToRoot=ルートディレクトリへ\n"
		L"F:ToTab=指定番号/キャプションのタブへ\n"
		L"F:ToText=テキストプレビューへ\n"
		L"F:TrimTagData=タグデータの整理\n"
		L"F:UndoRename=直前の改名を元に戻す\n"
		L"F:UnPack=反対パスに解凍\n"
		L"F:UnPackToCurr=カレントパスに解凍\n"
		L"F:UpdateFromArc=アーカイブから更新\n"
		L"F:ViewIniFile=INIファイルの閲覧\n"
		L"F:ViewTail=テキストファイルの末尾を閲覧\n"
		L"F:WatchTail=テキストファイルの追加更新を監視\n"
		L"F:WidenCurList=カレント側リストの幅を広げる\n"
		L"F:WinMaximize=ウィンドウの最大化\n"
		L"F:WinMinimize=ウィンドウの最小化\n"
		L"F:WinNormal=ウィンドウを元のサイズに戻す\n"
		L"F:WinTerminal=Windows Terminal を起動\n"
		L"F:WorkItemDown=ワークリストの項目を1つ下に移動\n"
		L"F:WorkItemMove=選択ワークリスト項目をカーソル位置に移動\n"
		L"F:WorkItemUP=ワークリストの項目を1つ上に移動\n"
		L"F:XmlViewer=XMLビューア\n"
		L"FI:AddTag=項目にタグを追加\n"
		L"FI:DelTag=項目のタグを削除\n"
		L"FI:HomeWorkList=ホームワークリストを開く\n"
		L"FI:LoadBgImage=背景画像を読み込む\n"
		L"FI:LoadWorkList=ワークリストをファイルから読み込む\n"
		L"FI:MaskSelect=指定マスクにマッチするファイルを選択\n"
		L"FI:NewWorkList=新規ワークリストの作成\n"
		L"FI:NextMark=次の栞マーク項目へ\n"
		L"FI:PrevMark=前の栞マーク項目へ\n"
		L"FI:NextSameName=ファイル名主部が同じ次ファイルへ\n"
		L"FI:OpenByApp=独自の関連付けで開く\n"
		L"FI:OpenByWin=Windowsの関連付けで開く\n"
		L"FI:SaveAsWorkList=ワークリストに名前を付けて保存\n"
		L"FI:SaveWorkList=ワークリストを上書き保存\n"
		L"FI:SelAllFile=すべてのファイルを選択/解除\n"
		L"FI:SelMark=栞マーク項目を選択\n"
		L"FI:SelReverse=ファイルの選択状態を反転\n"
		L"FI:SelSameExt=拡張子が同じファイルを選択\n"
		L"FI:SelSameName=ファイル名主部が同じファイルを選択\n"
		L"FI:SelWorkItem=ワークリストの登録項目を選択\n"
		L"FI:SetInterpolation=縮小・拡大アルゴリズムを設定\n"
		L"FI:SetTag=項目にタグを設定\n"
		L"FI:SortDlg=ソートダイアログ\n"
		L"FI:SubViewer=サブビューアの表示\n"
		L"FI:TagSelect=指定タグを含む項目を選択\n"
		L"FI:UseTrash=削除にごみ箱を使う/使わない\n"
		L"FI:WorkList=ワークリスト\n"
		L"FL:CancelAllTask=すべてのタスクを中断\n"
		L"FL:ClearLog=ログをクリア\n"
		L"FL:PauseAllTask=すべてのタスクを一旦停止/再開\n"
		L"FL:Suspend=タスク予約項目の実行を保留/解除\n"
		L"FL:TaskMan=タスクマネージャ\n"
		L"FL:ToLeft=左ファイルリストへ\n"
		L"FL:ToRight=右ファイルリストへ\n"
		L"FL:ViewLog=ログをテキストビューアで表示\n"
		L"FS:ClearAll=すべての選択状態を解除\n"
		L"FSI:Select=選択/解除\n"
		L"FSVIL:HelpContents=ヘルプの目次/索引を表示\n"
		L"FSVIL:KeyList=キー割り当て一覧\n"
		L"FSVIL:OptionDlg=オプション設定\n"
		L"FV:BinaryEdit=ファイルのバイナリ編集\n"
		L"FV:CursorDownSel=選択しながらカーソルを下に移動\n"
		L"FV:CursorUpSel=選択しながらカーソルを上に移動\n"
		L"FV:EditHighlight=構文強調表示定義ファイルの編集\n"
		L"FV:EditHistory=最近編集したファイル一覧\n"
		L"FV:Grep=文字列検索(GREP)\n"
		L"FV:Grep2=文字列検索(grep フロントエンド)\n"
		L"FV:HtmlToText=テキストビューアでHTML→テキスト変換表示\n"
		L"FV:IncSearch=インクリメンタルサーチ\n"
		L"FV:FindTagName=tags からタグ名検索\n"
		L"FV:FixedLen=テキストビューアでCSV/TSVを固定長表示\n"
		L"FV:PageDownSel=選択しながら1ページ下に移動\n"
		L"FV:PageUpSel=選択しながら1ページ上に移動\n"
		L"FV:RegExChecker=正規表現チェッカー\n"
		L"FV:SetColor=テキストビューアの配色\n"
		L"FV:SetFontSize=フォントサイズを変更\n"
		L"FV:SetMargin=テキストビューアの左側余白を設定\n"
		L"FV:SetTab=テキストビューアのタブストップ幅を設定\n"
		L"FV:SetWidth=テキストビューアの折り返し幅を設定\n"
		L"FV:ShowCR=テキストビューアで改行を表示\n"
		L"FV:ShowIndent=テキストビューアのインデントガイドを表示\n"
		L"FV:ShowLineNo=テキストビューアの行番号を表示\n"
		L"FV:ShowRuby=テキストビューアでルビを表示\n"
		L"FV:ShowRuler=テキストビューアのルーラを表示\n"
		L"FV:ShowTAB=テキストビューアでタブを表示\n"
		L"FV:ViewHistory=最近閲覧したファイル一覧\n"
		L"FV:WebSearch=Webで検索\n"
		L"FV:ZoomReset=ズームを解除\n"
		L"FVL:CursorDown=カーソルを下に移動\n"
		L"FVL:CursorUp=カーソルを上に移動\n"
		L"FVI:AlphaBlend=メインウィンドウを透過表示\n"
		L"FVI:AppList=アプリケーション一覧\n"
		L"FVI:Calculator=電卓\n"
		L"FVI:ClearMark=すべての栞マークを解除\n"
		L"FVI:Close=閉じる\n"
		L"FVI:CopyFileInfo=ファイル情報をクリップボードにコピー\n"
		L"FVI:CmdFileList=コマンドファイル一覧\n"
		L"FVI:CmdHistory=コマンド履歴\n"
		L"FVI:DebugCmdFile=コマンドファイルのデバッグ実行\n"
		L"FVI:Delete=削除\n"
		L"FVI:Duplicate=NyanFiの二重起動\n"
		L"FVI:ExeCommands=指定したコマンドを実行\n"
		L"FVI:ExeMenuFile=メニューファイルの実行\n"
		L"FVI:ExeToolBtn=ツールボタンの実行\n"
		L"FVI:FileEdit=ファイルの編集\n"
		L"FVI:InputCommands=入力したコマンドを実行\n"
		L"FVI:ListFileInfo=ファイル情報をダイアログ表示\n"
		L"FVI:ListLog=ログを一覧で表示\n"
		L"FVI:Mark=栞マーク/解除\n"
		L"FVI:MarkList=栞マーク一覧\n"
		L"FVI:MenuBar=メニューバーの表示\n"
		L"FVI:NextNyanFi=次のNyanFiをアクティブに\n"
		L"FVI:PopupMainMenu=メインメニューをポップアップ表示\n"
		L"FVI:PrevNyanFi=前のNyanFiをアクティブに\n"
		L"FVI:PropertyDlg=プロパティダイアログを表示\n"
		L"FVI:ScrollDown=下にスクロール\n"
		L"FVI:ScrollUp=上にスクロール\n"
		L"FVI:ShowFileInfo=ファイル情報を強制的に表示\n"
		L"FVI:ShowFKeyBar=ファンクションキーバーの表示\n"
		L"FVI:ShowStatusBar=ステータスバーの表示\n"
		L"FVI:ShowToolBar=ツールバーを表示\n"
		L"FVI:ToolBarDlg=ツールバーの設定\n"
		L"FVI:WebMap=画像のGPS情報や指定地点の地図を開く\n"
		L"FVI:WinPos=ウィンドウの四辺を設定\n"
		L"FVIL:PageDown=1ページ下に移動\n"
		L"FVIL:PageUp=1ページ上に移動\n"
		L"FVI:ZoomIn=ズームイン\n"
		L"FVI:ZoomOut=ズームアウト\n"
		L"I:ColorPicker=カラーピッカー\n"
		L"I:DoublePage=見開き表示\n"
		L"I:EndFile=最後のファイルに移動\n"
		L"I:EqualSize=等倍表示\n"
		L"I:FittedSize=画面フィット表示\n"
		L"I:FlipHorz=左右反転\n"
		L"I:FlipVert=上下反転\n"
		L"I:FullScreen=全画面表示\n"
		L"I:GrayScale=グレースケール表示\n"
		L"I:Histogram=ヒストグラムの表示\n"
		L"I:JumpIndex=指定したインデックスに移動\n"
		L"I:Loupe=ルーペの表示\n"
		L"I:NextPage=サムネイルの次ページに移動\n"
		L"I:PageBind=見開き表示の綴じ方向を設定\n"
		L"I:PrevPage=サムネイルの前ページに移動\n"
		L"I:Print=画像の印刷\n"
		L"I:RotateLeft=左に90度回転\n"
		L"I:RotateRight=右に90度回転\n"
		L"I:ScrollLeft=左にスクロール\n"
		L"I:ScrollRight=右にスクロール\n"
		L"I:SendToWorkList=ワークリストに送る\n"
		L"I:ShowGrid=画像分割グリッドの表示\n"
		L"I:ShowSeekBar=シークバーの表示\n"
		L"I:Sidebar=サイドバーの表示\n"
		L"I:SimilarImage=画像の類似性によるソート\n"
		L"I:Thumbnail=サムネイルの表示\n"
		L"I:ThumbnailEx=サムネイルの全面表示/通常表示\n"
		L"I:TopFile=先頭ファイルに移動\n"
		L"I:WarnHighlight=白飛び警告\n"
		L"S:ClearIncKeyword=キーワードをクリア\n"
		L"S:IncMatchSelect=マッチする項目をすべて選択\n"
		L"S:IncSearchDown=マッチする項目を下方向検索\n"
		L"S:IncSearchExit=インクリメンタルサーチから抜ける\n"
		L"S:IncSearchTop=マッチする項目を先頭から再検索\n"
		L"S:IncSearchUp=マッチする項目を上方向検索\n"
		L"S:KeywordHistory=キーワード履歴を参照\n"
		L"S:MigemoMode=Migemoモードの切り換え\n"
		L"S:NormalMode=通常のサーチモードに戻る\n"
		L"S:SelectDown=選択/解除後、下方向に検索\n"
		L"V:BackViewHist=テキストビューアの履歴を戻る\n"
		L"V:BitmapView=ビットマップビューの表示\n"
		L"V:BoxSelMode=箱形選択モードの開始/解除\n"
		L"V:ChangeCodePage=文字コード変更\n"
		L"V:ChangeViewMode=テキスト/バイナリ表示の切り換え\n"
		L"V:CharInfo=文字情報の表示\n"
		L"V:CsvCalc=CSV/TSV項目の集計\n"
		L"V:CsvGraph=CSV/TSV項目のグラフ\n"
		L"V:CsvRecord=CSV/TSVレコードの表示\n"
		L"V:CursorLeft=カーソルを左に移動\n"
		L"V:CursorLeftSel=選択しながらカーソルを左に移動\n"
		L"V:CursorRight=カーソルを右に移動\n"
		L"V:CursorRightSel=選択しながらカーソルを右に移動\n"
		L"V:ExportCsv=CSV/TSVエクスポート\n"
		L"V:FindDown=下方向に再検索\n"
		L"V:FindLinkDown=リンク先を下方向に検索\n"
		L"V:FindLinkUp=リンク先を上方向に検索\n"
		L"V:FindMarkDown=マーク行を下方向に検索\n"
		L"V:FindMarkUp=マーク行を上方向に検索\n"
		L"V:FindSelDown=選択文字列を下方向に検索\n"
		L"V:FindSelUp=選択文字列を上方向に検索\n"
		L"V:FindText=文字列検索\n"
		L"V:FindUp=上方向に再検索\n"
		L"V:FunctionList=関数一覧\n"
		L"V:HelpCurWord=カーソル位置の単語を指定ヘルプで検索\n"
		L"V:Highlight=マッチ語を強調表示\n"
		L"V:Inspector=インスペクタの表示\n"
		L"V:ImgPreview=イメージプレビュー\n"
		L"V:JumpLine=指定行番号に移動\n"
		L"V:LineEnd=行末に移動\n"
		L"V:LineEndSel=選択しながら行末に移動\n"
		L"V:LineTop=行頭に移動\n"
		L"V:LineTopSel=選択しながら行頭に移動\n"
		L"V:OpenURL=URLを開く\n"
		L"V:ReloadFile=ファイルの再読み込み\n"
		L"V:SaveDump=ダンプリストをファイルに保存\n"
		L"V:ScrollCursorDown=スクロールしながら下に移動\n"
		L"V:ScrollCursorUp=スクロールしながら上に移動\n"
		L"V:SearchPair=対応する括弧を検索\n"
		L"V:SelCurWord=カーソル位置の単語を選択\n"
		L"V:SelLine=カーソル行を選択\n"
		L"V:SelLineCR=カーソル行全体を改行単位で選択\n"
		L"V:SelectAll=すべて選択\n"
		L"V:SelectFile=表示中ファイルを選択/解除\n"
		L"V:SelectMode=選択モードの開始/解除\n"
		L"V:SetTopAddr=先頭アドレスを設定\n"
		L"V:SetUserDefStr=ユーザ定義文字列を設定\n"
		L"V:Sort=テキスト全体を改行単位でソート\n"
		L"V:SwitchSameName=ファイル名主部が同じ次のファイルに切り換え\n"
		L"V:SwitchSrcHdr=ヘッダ/ソースファイルの切り換え\n"
		L"V:TagJump=エディタでタグジャンプ\n"
		L"V:TagJumpDirect=エディタでダイレクトタグジャンプ\n"
		L"V:TagView=ビューアでタグジャンプ\n"
		L"V:TagViewDirect=ビューアでダイレクトタグジャンプ\n"
		L"V:TextEnd=最後尾に移動\n"
		L"V:TextEndSel=選択しながら最後尾に移動\n"
		L"V:TextTop=先頭に移動\n"
		L"V:TextTopSel=選択しながら先頭に移動\n"
		L"V:UserDefList=ユーザ定義文字列一覧\n"
		L"V:WordLeft=前の単語に移動\n"
		L"V:WordRight=次の単語に移動\n"
		L"VIL:ClipCopy=クリップボードにコピー\n"
		L"VI:NextFile=次のファイルを表示\n"
		L"VI:PrevFile=前のファイルを表示\n"
		L"VL:NextErr=次のエラー位置へ\n"
		L"VL:PrevErr=前のエラー位置へ\n"
		L"InitialSearch=頭文字サーチ\n";

	s_list->BeginUpdate();
	try {
		s_list->Clear();
		for (int i=0; i<c_list->Count; i++) {
			UnicodeString lbuf = c_list->Strings[i];
			if (!ContainsStr(lbuf, L":")) continue;
			UnicodeString ct = split_tkn(lbuf, L':');
			c_list->Strings[i] = lbuf;
			UnicodeString cmd = get_tkn(lbuf, L'=');
			for (int j=1; j<=ct.Length(); j++) {
				s_list->Add(ct.SubString(j, 1) + L":" + cmd);
			}
		}
		s_list->Sort();
	}
	__finally {
		s_list->EndUpdate();
	}
	}
	__finally {
		c_list->EndUpdate();
	}
}

//---------------------------------------------------------------------------
//コマンドのパラメータ一覧を取得
//---------------------------------------------------------------------------
void get_PrmList(
	UnicodeString cmd,		//コマンド
	int id_idx,				//"FSVIL" モードのインデックス(0ベース)
	TStringList *p_list,	//[o] パラメータ一覧
	TComboBox *cp)			//コンボボックス	(default = NULL)
{
	if (cp) {
		cp->Clear();
		cp->Style	= csDropDownList;
		cp->Text	= EmptyStr;
		cp->Enabled = false;

		if (contained_wd_i(
			L"AddTag|AppList|CalcDirSize|CalcDirSizeAll|Calculator|CalendarPreview|ChangeDir|ChangeOppDir|Clone|CloneToCurr|"
			L"ContextMenu|ConvertHtm2Txt|Copy|CopyTo|CountLines|CreateDir|CursorDown|CursorTop|CursorUp|DateSelect|"
			L"DebugCmdFile|Delete|DistributionDlg|ExeCommands|ExeMenuFile|FileEdit|FileRun|Filter|FindDown|"
			L"FindFileDirDlg|FindFileDlg|FindTag|FindUp|FTPChmod|FunctionList|GitDiff|GitViewer|Grep|Grep2|HelpCurWord|"
			L"HtmlToText|IncSearch|InputCommands|JumpIndex|JumpLine|JumpTo|ListArchive|ListDuration|ListExpFunc|"
			L"ListNyanFi|ListTail|ListText|ListTree|LoadBgImage|LoadResultList|LoadFindSet|LoadTabGroup|LoadWorkList|"
			L"LockKeyMouse|Mark|MaskFind|MaskSelect|MatchSelect|MonitorOff|Move|MoveTo|NameFromClip|NewTextFile|"
			L"OpenByApp|OpenByExp|OpenByWin|OpenStandard|OpenURL|Pack|PackToCurr|PlayList|PropertyDlg|RegExChecker|"
			L"Restart|SaveAsTabGroup|ScrollCursorDown|ScrollCursorUp|ScrollDown|ScrollDownLog|ScrollDownText|"
			L"ScrollUp|ScrollUpLog|ScrollUpText|SelByList|SetColor|SetDirTime|SetFontSize|SetInterpolation|"
			L"SetMargin|SetPathMask|SetSttBarFmt|SetSubSize|SetTab|SetTag|SetUserDefStr|SetWidth|ShareList|"
			L"SimilarImage|SimilarSort|SortDlg|SubDirList|TagJumpDirect|TagSelect|TagViewDirect|TextViewer|ToLeft|"
			L"ToOppSameHash|ToRight|ToTab|UnPack|UnPackToCurr|ViewTail|WatchTail|WidenCurList|WinPos",
			cmd))
		{
			cp->Style	= csDropDown;
			cp->Enabled = true;
		}
	}
	if (!p_list) return;

	UnicodeString params;

	if (SameText(cmd, L"AddTab")) {
		params = L"\nNX : 現タブの次に挿入\nPR : 現タブの前に挿入";
	}
	else if (SameText(cmd, L"AlphaBlend")) {
		if (cp) cp->Style = csDropDown;
		params = L"\r\nIN : 透明度を入力\r\n";
	}
	else if (SameText(cmd, L"AppList")) {
		params.sprintf(L"%s",
			L"\n"
			L"FA : 一覧側にフォーカス\n"
			L"FL : ランチャー側にフォーカス\n"
			L"FI : ランチャー側にフォーカス(INC.サーチ)\n"
			L"AO : 一覧のみ表示\n"
			L"LO : ランチャーのみ表示\n"
			L"LI : ランチャーのみ表示(INC.サーチ)\n"
			L"FZ : あいまい検索(INC.サーチ)\n"
			L"AS : スタートメニュー項目を追加(INC.サーチ)\n");
	}
	else if (SameText(cmd, L"BgImgMode")) {
		params.sprintf(L"%s",
			L"OFF : 非表示\n"
			L"1 : 2画面にわたって表示\n"
			L"2 : それぞれに表示\n"
			L"3 : デスクトップ背景を表示\n"
			L"^1 : 2画面にわたって表示/非表示\n"
			L"^2 : それぞれに表示/非表示\n"
			L"^3 : デスクトップ背景を表示/非表示\n");
	}
	else if (contained_wd_i(L"CursorUp|CursorDown|ScrollCursorDown|ScrollCursorUp|ScrollDown|ScrollUp", cmd)) {
		if (id_idx!=4) {
			params = L"\nHP : 半ページ分\nFP : 1ページ分\n";
			if (id_idx==0 && contained_wd_i(L"CursorUp|CursorDown", cmd)) {
				params += L"SL : 選択項目へ\n";
			}
		}
	}
	else if (SameText(cmd, L"CursorTop")) {
		params = L"\r\nTF : 最初のファイルに移動\r\n";
	}
	else if (contained_wd_i(L"CalcDirSize|CalcDirSizeAll", cmd)) {
		params.sprintf(L"%s",
			L"\n"
			L"FC : ファイル数、サブディレクトリ数を表示\n"
			L"LO : 結果をログに出力\n"
			L"CC : 結果をクリップボードにコピー\n"
			L"LS : 結果を一覧表示\n"
			L"SA : 結果をサイズの小さい順にソート\n"
			L"SD : 結果をサイズの大きい順にソート\n");
		if (SameText(cmd, L"CalcDirSizeAll")) {
			params += L"SG : グラフ表示(対カレント)\nDG : グラフ表示(対ドライブ)\n";
		}
	}
	else if (SameText(cmd, L"Calculator")) {
		params = L"\nCB : クリップボードを介して計算\n";
	}
	else if (SameText(cmd, L"CalendarPreview")) {
		params = L"\nNX : 翌月を表示\nPR : 前月を表示\n";
	}
	else if (SameText(cmd, L"ChangeCodePage")) {
		params.sprintf(L"%s",
			L"\n"
			L"932 :   Shift_JIS\n"
			L"50220 : JIS(ISO-2022-JP)\n"
			L"20932 : EUC-JP\n"
			L"1252 :  Latin-1\n"
			L"65001 : UTF-8\n"
			L"1200 :  UTF-16\n");
	}
	else if (contained_wd_i(L"ChangeDrive|DriveGraph|EjectDrive", cmd)) {
		for (int i=0; i<26; i++) params.cat_sprintf(L"%c\n", L'A'+i);	//英字
		if (SameText(cmd, L"EjectDrive")) params += L". : カレントドライブ\n";
		if (SameText(cmd, L"DriveGraph")) params = L"\n" + params;
	}
	else if (SameText(cmd, L"CheckUpdate")) {
		params = (L"\nNC : 保存場所の選択、確認なし\n");
	}
	else if (SameText(cmd, L"ClearAll")) {
		params = L"\nAL : 左右すべての選択状態を解除\n";
	}
	else if (SameText(cmd, L"ClearMark")) {
		params = L"\nAC : すべての場所のすべてのマークを解除\n";
	}
	else if (SameText(cmd, L"ClipCopy")) {
		if (id_idx==2) {
			params = L"\nAD : 現在の内容に追加\n";
		}
		else if (id_idx==3) {
			params = L"\nVI : 表示されている状態でコピー\n";
		}
	}
	else if (SameText(cmd, L"Close") && id_idx==2) {
		params = L"\nAL : すべての別ウィンドウを閉じる\n";
	}
	else if (contained_wd_i(L"CommandPrompt|PowerShell", cmd)) {
		params = L"\nRA : 管理者として実行(デフォルト)\nRC : 管理者として実行(カレント)\n";
	}
	else if (SameText(cmd,L"WinTerminal")) {
		params = L"\nRA : 管理者として実行\n";
	}
	else if (SameText(cmd, L"CompareDlg")) {
		params = L"\nCS : 大文字・小文字を区別\nNC : ダイアログを出さず、名前のみ比較\n";
	}
	else if (contained_wd_i(L"CompareHash|GetHash|ToOppSameHash", cmd)) {
		params.sprintf(L"\n%s", HASH_ALG_LIST);
		if (SameText(cmd, L"GetHash"))		params += L"IN : 入力文字列のハッシュ値を取得\n";
		if (SameText(cmd, L"ToOppSameHash")) params += L"NO : 反対側へ移動しない\n";
		if (SameText(cmd, L"CompareHash"))   params += L"OS : 不一致ファイルを反対側で選択\n";
	}
	else if (SameText(cmd, L"CompressDir")) {
		params.sprintf(L"%s",
			L"\n"
			L"UN : 圧縮属性を解除\n"
			L"AL : すべての種類のファイルを圧縮\n");
	}
	else if (SameText(cmd, L"ConvertDoc2Txt")) {
		params.sprintf(L"%s",
			L"\n"
			L"SJ : Shift_JIS で出力(デフォルト)\n"
			L"IJ : ISO-2022-JP で出力\n"
			L"EJ : EUC-JP で出力\n"
			L"U8 : UTF-8 で出力\n"
			L"UL : UTF-16 で出力\n"
			L"UB : UTF-16BE で出力\n");
	}
	else if (SameText(cmd, L"ConvertHtm2Txt")) {
		params.sprintf(L"%s",
			L"\n"
			L"HD : ヘッダ情報を挿入\n"
			L"MD : Markdown記法に変換\n"
			L"TX : 通常テキストに変換\n");
	}
	else if (SameText(cmd, L"ConvertImage")) {
		params = L"\nCB : クリップボードの内容を変換・保存\n";
	}
	else if (SameText(cmd, L"CopyDir")) {
		params.sprintf(L"%s",
			L"\n"
			L"TO : コピー先を入力\n"
			L"KT : タイムスタンプを維持\n"
			L"NS : サブディレクトリを除外\n"
			L"CC : ディレクトリ名をクリップボードにコピー\n"
			L"LS : ディレクトリ名を一覧表示\n");
	}
	else if (contained_wd_i(L"CopyFileName|ListFileName", cmd)) {
		if (cp) cp->Style = csDropDown;
		params = L"\nFN : ファイル名部分のみ\n";
		if (SameText(cmd, L"ListFileName")) params += L"CH : クリップボードへのコピー履歴を表示\n";
	}
	else if (SameText(cmd, L"CreateDir")) {
		params = L"\r\nIN : デフォルト名を指定して入力\r\n";
	}
	else if (contained_wd_i(L"CsrDirToOpp|LinkToOpp|SwapLR", cmd)) {
		params = L"\nTO : 反対側へ移動\n";
		if (SameText(cmd, L"CsrDirToOpp")) params += L"LK : 反対側への反映動作を維持/解除\n";
	}
	else if (contained_wd_i(L"CurrFromOpp|CurrToOpp", cmd)) {
		params = L"\nSL : 選択状態を反映\n";
		if (SameText(cmd, L"CurrToOpp")) params += L"TO : 反対側へ移動\n";
	}
	else if (SameText(cmd, L"CursorEnd")) {
		params = L"\nAO : 有効なワークリスト項目に移動\n";
	}
	else if (SameText(cmd, L"DateSelect")) {
		params = L"\nTD : 今日付のファイル\nCP : カーソル位置と同じ日付のファイル\n";
	}
	else if (SameText(cmd, L"DeleteADS")) {
		params = L"\nZI : Zone.Identifier のみ削除\nTC : サムネイルキャッシュのみ削除\n";
	}
	else if (SameText(cmd, L"DelJpgExif")) {
		params = L"\nKT : タイムスタンプを維持\n";
	}
	else if (SameText(cmd, L"DiffDir")) {
		params.sprintf(L"%s",
			L"\n"
			L"CS : 大文字・小文字を区別\n"
			L"AL : マスク *.*、サブディレクトリも対象として直ちに比較実行\n"
			L"DL : 前回の条件で直ちに比較実行\n");
	}
	else if (SameText(cmd, L"DirHistory")) {
		params.sprintf(L"%s",
			L"\n"
			L"GA : 全体履歴を表示\n"
			L"GS : 全体履歴を表示(ソート/重複削除)\n"
			L"FM : 全体履歴をフィルタ検索\n"
			L"AC : カレント側の履歴をすべて削除\n"
			L"GC : 全体履歴をすべて削除\n"
			L"RD : 最近使ったディレクトリを表示\n");
	}
	else if (SameText(cmd, L"DistributionDlg")) {
		params.sprintf(L"%s",
			L"\n"
			L"XC : 確認なしで直ちにコピー\n"
			L"XM : 確認なしで直ちに移動\n"
			L"SN : ファイルリストからマスクと振分先を設定\n");
	}
	else if (SameText(cmd, L"DotNyanDlg")) {
		params = L"\nRS : カレント側に .nyanfi を再適用\n";
	}
	else if (SameText(cmd, L"Duplicate")) {
		params = L"\nRA : 管理者として二重起動\nDM : 一般ユーザに降格して二重起動\n";
	}
	else if (contained_wd_i(L"EditHistory|ViewHistory", cmd)) {
		params = L"\nFF : フィルタ欄にフォーカス\nAC : 履歴をすべて消去\n";
	}
	else if (SameText(cmd, L"ExeCommandLine")) {
		params = L"\nFN : カーソル位置のファイル名を入力\nLC : 前回のコマンドを初期表示\n";
	}
	else if (SameText(cmd, L"ExtractIcon")) {
		if (cp) cp->Style = csDropDown;
		params = L"\nSI : スモールアイコンを抽出\n";
	}
	else if (SameText(cmd, L"FileEdit") && id_idx==0) {
		params = L"\nOS : 反対側で選択中のファイルも開く\n";
	}
	else if (SameText(cmd, L"FileExtList")) {
		params = L"\nCP : カーソル位置のディレクトリが対象\n";
	}
	else if (SameText(cmd, L"Filter")) {
		params = L"\nCS : 大小文字を区別\nCA : 実行前に選択マスクを解除\nFZ : あいまい検索\n";
	}
	else if (SameText(cmd, L"FindDuplDlg")) {
		params = L"\nLR : 左右で検索して重複ファイルを選択\n";
	}
	else if (contained_wd_i(L"FindFileDlg|FindFileDirDlg", cmd)) {
		params.sprintf(L"%s",
			L"\n"
			L"NM : マスク欄を非表示\n"
			L"FK : 検索語欄にフォーカス\n"
			L"R0 : 「サブディレクトリも検索」オフ\n"
			L"R1 : 「サブディレクトリも検索」オン\n"
			L"NT : ごみ箱内は検索しない\n");
		if (SameText(cmd, L"FindFileDlg")) {
			params.cat_sprintf(L"%s",
				L"X0 : 「拡張検索」オフ\n"
				L"X1 : 「拡張検索」オン\n"
				L"A0 : 「アーカイブ内も検索」オフ\n"
				L"A1 : 「アーカイブ内も検索」オン\n"
				L"* : リストファイルの選択ダイアログを表示\n"
				L"$STARTMENU : スタートメニューを検索\n"
				L"$STARTUP : スタートアップを検索\n"
				L"$DESKTOP : デスクトップを検索\n"
				L"$DOCUMENT : ドキュメントを検索\n"
				L"$PICTURE : ピクチャを検索\n"
				L"$VIDEO : ビデオを検索\n"
				L"$MUSIC : ミュージックを検索\n");
		}
	}
	else if (SameText(cmd, L"FindHardLink")) {
		params = L"\nOP : 結果リストから反対側へ反映\n";
	}
	else if (SameText(cmd, L"FindMark")) {
		params = L"\nAL : すべてのマーク項目を検索\n";
	}
	else if (contained_wd_i(L"FindTag|AddTag|SetTag|TagSelect", cmd)) {
		params = L"\n; : 入力ボックスでタグを指定\n";
		if (usr_TAG && usr_TAG->TagNameList && usr_TAG->TagRWLock) {
			ReadLockGuard lock(usr_TAG->TagRWLock);
			params += usr_TAG->TagNameList->Text;
		}
	}
	else if (SameText(cmd, L"FindTagName")) {
		params = L"\nEJ : テキストエディタでダイレクトタグジャンプ\n";
		if (id_idx==2) params += L"CO : 現在のファイルのみを検索\n";
	}
	else if (contained_wd_i(L"FindSelDown|FindSelUp", cmd)) {
		params = L"\nEM : マッチ語を強調表示\n";
	}
	else if (SameText(cmd, L"FixTabPath")) {
		params = L"\nON : カレント側を固定\nOFF : 固定解除\n";
	}
	else if (SameText(cmd, L"FunctionList")) {
		params = L"\nFF : フィルタ欄にフォーカス\nFZ : あいまい検索\n";
	}
	else if (SameText(cmd, L"GitDiff")) {
		params = L"\nHD : HEAD から差分を表示\nXT : 外部diffツールで表示\n";
	}
	else if (SameText(cmd, L"GitViewer")) {
		params.sprintf(L"%s",
			L"\n"
			L"N0 : コミット履歴数の制限を外す\n"
			L"N30 : コミット履歴数を制限する\n"
			L"CP : カーソル位置ファイルのコミット履歴を表示\n");
	}
	else if (SameText(cmd, L"HelpContents")) {
		params = L"\nCI : コマンドの索引\nFI : コマンドの機能別索引\nCH : 変更履歴\n";
	}
	else if (SameText(cmd, L"IncSearch")) {
		params = L"\nMM : Migemoモード\nNM : 通常モード\n";
		if (id_idx==0) params += L"FM : フィルタマスク・モード\nCA : 実行前に選択マスクを解除\n";
	}
	else if (SameText(cmd, L"InputDir")) {
		params.sprintf(L"%s",
			L"\n"
			L"ND : ダイアログを表示しないで入力\n"
			L"ND2 : ND でドロップダウンを開いて表示\n"
			L"SD : フォルダ参照ダイアログを表示\n"
			L"CB : クリップボード内容のディレクトリに移動\n");
	}
	else if (SameText(cmd, L"JumpLine")) {
		params = L"\nST : スティッキー行に移動\n";
	}
	else if (SameText(cmd, L"JsonViewer")) {
		params = L"\nCB : クリップボード内容を表示\n";
	}
	else if (SameText(cmd, L"DriveList")) {
		params.sprintf(L"%s",
			L"\n"
			L"ND : ポップアップメニューで選択\n"
			L"NS : ポップアップメニューで選択(空き容量非表示)\n");
	}
	else if (SameText(cmd, L"InputCommands")) {
		params = L"\nFZ : あいまい検索\nEL : エコー、コマンドファイルの行番号表示\n";
	}
	else if (contained_wd_i(
		L"CmdFileList|CmdHistory|ListClipboard|MarkList|KeyList|RepositoryList|SpecialDirList|UserDefList",
		cmd))
	{
		params = L"\nFF : フィルタ欄にフォーカス\n";
	}
	else if (contained_wd_i(L"Exit|Close", cmd)) {
		params = L"\nNS : INIファイルを保存しない\nNX : 他のNyanFiを終了させない\n";
	}
	else if (SameText(cmd, L"ExPopupMenu")) {
		params = L"\nMN : 追加メニューのみ表示\nTL : 外部ツールのみ表示\n";
	}
	else if (SameText(cmd, L"Library")) {
		params = L"\nSD : 選択ダイアログを表示\n* : 選択メニューを表示\n";
		UnicodeString pnam = cv_env_str(L"%APPDATA%\\Microsoft\\Windows\\Libraries\\");
		auto lst = std::make_unique<TStringList>();
		get_files(pnam, L"*.library-ms", lst.get());
		for (int i=0; i<lst->Count; i++)
			params.cat_sprintf(L"%s\n", get_base_name(lst->Strings[i]).c_str());
	}
	else if (contained_wd_i(L"CountLines|ListArchive|ListDuration|ListExpFunc", cmd)) {
		params = L"\nCC : 結果をクリップボードにコピー\nLS : 結果を一覧表示\n";
		if (SameText(cmd, L"ListExpFunc"))
			params += L"SN : 名前順にソート\nSI : インデックス順にソート\nSR : RVA順にソート\n";
	}
	else if (SameText(cmd, L"ListNyanFi")) {
		params.sprintf(L"%s",
			L"\n"
			L"CC : 結果をクリップボードにコピー\n"
			L"LS : 結果を一覧表示\n"
			L"ED : エディタ情報を追加\n"
			L"XT : 外部ツール情報を追加\n");
	}
	else if (contained_wd_i(L"ListLog|ListText", cmd)) {
		params = L"\nFF : フィルタ欄にフォーカス\nEO : エラー箇所の絞り込み表示\n";
	}
	else if (SameText(cmd, L"ListTail")) {
		params = L"\nTE : 最後尾に移動\nFF : フィルタ欄にフォーカス\n";
	}
	else if (SameText(cmd, L"LoadFindSet")) {
		params = L"\n* : 検索設定ファイルをポップアップメニューで選択\n";
	}
	else if (SameText(cmd, L"LockComputer")) {
		params = L"\nMO : ディスプレイの電源を切る\n";
	}
	else if (SameText(cmd, L"Mark") && (id_idx==0 || id_idx==3)) {
		params = L"\nND : カーソルを移動しない\nIM : メモを入力\nSL : 選択項目に一括適用\n";
	}
	else if (SameText(cmd, L"MonitorOff")) {
		params = L"\nLK : コンピュータをロックする\nKM : キーボード/マウスをロックする\n";
	}
	else if (SameText(cmd, L"MoveTab")) {
		params = L"\nTP : 先頭に移動\nED : 最後に移動\nPR : １つ前に移動\n";
	}
	else if (SameText(cmd, L"NameFromClip")) {
		params = L"\nRC : ファイル名主部の文字置換を適用\n";
	}
	else if (contained_wd_i(L"NextFile|PrevFile", cmd)) {
		if (id_idx==3) params = L"\nF1 : 見開き表示でも1ファイルずつ移動\n";
	}
	else if (SameText(cmd, L"NextNyanFi")) {
		params = L"\nDN : なければ二重起動\n";
	}
	else if (contained_wd_i(L"OpenByApp|OpenByWin", cmd)) {
		params = L"\nDM : 一般ユーザに降格して開く";
	}
	else if (SameText(cmd, L"OpenCtrlPanel")) {
		params = L"\nGM : GodModeで開く\n";
	}
	else if (SameText(cmd, L"PageBind")) {
		params = L"\nR : 右綴じ\nL : 左綴じ\n";
	}
	else if (SameText(cmd, L"Paste")) {
		params = L"\nCL : 同名時にクローン化\nEX : テキスト/画像なら新規保存\n";
	}
	else if (SameText(cmd, L"PlayList")) {
		params.sprintf(L"%s",
			L"\n"
			L"RP : リピート再生\n"
			L"SF : シャッフル再生\n"
			L"SR : シャッフル・リピート再生\n"
			L"NX : 次の曲へ\n"
			L"PR : 前の曲へ\n"
			L"PS : 一時停止\n"
			L"RS : 再開\n"
			L"PP : 再生/一時停止\n"
			L"FI : ファイル情報を表示\n"
			L"LS : プレイリストを表示\n"
			L"CA : 停止してプレイリストをクリア\n");
	}
	else if (SameText(cmd, L"PopupMainMenu")) {
		params.sprintf(L"%s",
			L"\n"
			L"F : ファイル\n"
			L"E : 編集\n"
			L"S : 検索\n"
			L"V : 表示\n"
			L"L : 一覧\n"
			L"T : ツール\n"
			L"O : 設定\n"
			L"H : ヘルプ\n");
	}
	else if (SameText(cmd, L"RecentList")) {
		params = L"\nAC : 最近使ったすべての項目を削除\nBC : リンク切れ項目を整理\n";
	}
	else if (contained_wd_i(L"RegDirDlg|PathMaskDlg", cmd)) {
		params = L"\nND : ポップアップメニューで選択\n";
		if (SameText(cmd, L"RegDirDlg")) params += L"AD : 追加モード\n";
	}
	else if (contained_wd_i(L"RegDirPopup|PushDir|PopDir", cmd)) {
		params = L"\nOP : 反対側で実行\n";
	}
	else if (SameText(cmd, L"ReloadList")) {
		params = L"\nCO : カレントのみ更新\nHL : ハードリンクのタイムスタンプ更新\nOFF : 更新禁止\n";
	}
	else if (SameText(cmd, L"RenameDlg")) {
		params = L"\nED : リストの編集による改名\n";
	}
	else if (SameText(cmd, L"Restart")) {
		params = L"\nNS : INIファイルを保存しない\nRA : 管理者として再起動\nDM : 管理者から降格して再起動\n";
	}
	else if (SameText(cmd, L"SaveAsWorkList")) {
		params = L"\nFL : カレントの内容をワークリストとして保存\n";
	}
	else if (contained_wd_i(L"ScrollUpLog|ScrollUpText|ScrollDownLog|ScrollDownText", cmd)) {
		params = L"\nHP : 半ページ分\nFP : 1ページ分\n";
		params.cat_sprintf(L"%s\n", ContainsText(cmd, L"Down")? L"ED : 最後へ" : L"TP : 先頭へ");
	}
	else if (SameText(cmd, L"SelByList")) {
		params.sprintf(L"%s",
			L"\n"
			L"LR : カレント/反対側の両方で選択\n"
			L"SM : 選択された項目だけを残す(選択マスク)\n"
			L"CP : カーソル位置のリストファイルでカレント側を選択\n"
			L"OP : カーソル位置のリストファイルで反対側を選択\n");
	}
	else if (SameText(cmd, L"SelCurWord")) {
		params = L"\nEX : 選択範囲を拡張\n";
	}
	else if (SameText(cmd, L"Select") && (id_idx==0 || id_idx==3)) {
		if (cp) cp->Style = csDropDown;
		params = L"\n";
		if (id_idx==0) params += L"IN : 繰り返し回数を入力\nRG : 前/後の選択項目まで範囲選択\n";
		params += L"ND : カーソルを移動しない\n";
	}
	else if (SameText(cmd, L"SelectFile")) {
		params = L"\nNX : 次のファイルを表示\n";
	}
	else if (SameText(cmd, L"SelEmptyDir")) {
		params = L"\nNF : ファイルが含まれていなければ選択\n";
	}
	else if (SameText(cmd, L"SelOnlyCur")) {
		params = L"\nOD : ディレクトリだけを選択\nFD : ファイルとディレクトリの両方を選択\n";
	}
	else if (contained_wd_i(L"MarkMask|SelMask", cmd)) {
		params = L"\nCA : マスクを解除\n";
	}
	else if (SameText(cmd, L"SetColor")) {
		params = L"\nRS : 配色をリセット\n";
	}
	else if (SameText(cmd, L"SetFolderIcon")) {
		params.sprintf(L"%s",
			L"\n"
			L"ND : ポップアップメニューで選択\n"
			L"RS : デフォルトアイコンに戻す\n");
	}
	else if (SameText(cmd, L"SetInterpolation")) {
		params.sprintf(L"%s",
			L"N : ニアレストネイバー\n"
			L"L : バイリニア\n"
			L"C : バイキュービック\n"
			L"F : ファントリサンプリング\n"
			L"H : 高品質バイキュービック\n"
			L"X : 補間しない\n");
	}
	else if (SameText(cmd, L"SetPathMask")) {
		params = L"\nEX : カーソル位置の拡張子でマスク\n";
	}
	else if (SameText(cmd, L"SetTopAddr")) {
		params.sprintf(L"%s",
			L"\n"
			L"TP : 先頭アドレスを先頭に\n"
			L"NX : 先頭アドレスを後続部に\n"
			L"PR : 先頭アドレスを先行部に\n"
			L"ED : 終端アドレスを最後に\n");
	}
	else if (SameText(cmd, L"ShowFileInfo") && id_idx!=2) {
		params = L"\nSD : ダイアログで表示\n";
	}
	else if (SameText(cmd, L"SimilarImage")) {
		params.sprintf(L"%s",
			L"\n"
			L"DH : dHash でソート\n"
			L"AH : aHash でソート\n"
			L"PH : pHash でソート\n"
			L"HG : カラーヒストグラムでソート(DH|AH|PH と併用可)\n"
			L"CC : 中央部をクロップして比較\n"
			L"CB : クリップボード内容との類似性でソート\n");
	}
	else if (SameText(cmd, L"SimilarSort")) {
		params.sprintf(L"%s",
			L"\n"
			L"IX : 拡張子を無視\n"
			L"IC : 大小文字を無視\n"
			L"IN : 数字部分を無視\n"
			L"IF : 全角/半角を無視\n"
			L"IA : IX、IC、IN、IFをすべて適用\n");
	}
	else if (SameText(cmd, L"Sort")) {
		params = L"\nAO : 昇順\nDO : 降順\n";
	}
	else if (SameText(cmd, L"SortDlg")) {
		params.sprintf(L"%s",
		 	L"\n"
			L"F : 名前順\n"
			L"E : 拡張子順\n"
			L"D : 更新日時順\n"
			L"S : サイズ順\n"
			L"A : 属性順\n"
			L"U : なし\n"
			L"L : 場所順(結果リスト)\n"
			L"FE : 名前/拡張子順 トグル切り替え\n"
			L"FD : 名前/更新日時順 トグル切り替え\n"
			L"FS : 名前/サイズ順 トグル切り替え\n"
			L"ED : 拡張子/更新日時順 トグル切り替え\n"
			L"ES : 拡張子/サイズ順 トグル切り替え\n"
			L"DS : 更新日時順/サイズ順 トグル切り替え\n"
			L"IV : 現在のソート方法を逆順に\n"
			L"IA : すべてのソート方法を逆順に\n"
			L"XN : ディレクトリ - ファイルと同じ\n"
			L"XF : ディレクトリ - 名前\n"
			L"XD : ディレクトリ - 更新日時\n"
			L"XS : ディレクトリ - サイズ\n"
			L"XA : ディレクトリ - 属性\n"
			L"XX : ディレクトリを区別しない\n"
			L"XI : アイコン(ファイルが名前/拡張子の場合)\n"
			L"XNX : ファイルと同じ/ディレクトリを区別しない トグル切り替え\n"
			L"XNI : ファイルと同じ/アイコン トグル切り替え\n");
	}
	else if (SameText(cmd, L"SubDirList")) {
		params = L"\nND : ポップアップメニューで選択\n";
	}
	else if (SameText(cmd, L"SwapName")) {
		params = L"\nLR : 左右で入れ替え\n";
	}
	else if (SameText(cmd, L"TabHome")) {
		params = L"\nAL : すべてのタブに適用\nCO : カレントのみに適用\n";
	}
	else if (contained_wd_i(L"TagJump|TagView", cmd)) {
		params = L"\nDJ : 見つからなければダイレクトタグジャンプ\n";
	}
	else if (contained_wd_i(L"TextViewer|ImageViewer", cmd)) {
		params = L"\nCB : クリップボードの内容を表示\nNN : 次のNyanFiで表示\n";
		if (SameText(cmd, L"TextViewer")) params += L"XW : 別ウィンドウで表示\n";
	}
	else if (SameText(cmd, L"ToLeft")) {
		params.sprintf(L"%s",
			L"\n"
			L"RP : 左側なら親ディレクトリへ\n"
			L"DL : ルートならドライブ/共有フォルダ一覧を表示\n"
			L"DP : ルートならドライブ選択メニューを表示\n");
	}
	else if (SameText(cmd, L"ToRight")) {
		params.sprintf(L"%s",
			L"\n"
			L"RP : 左側なら親ディレクトリへ\n"
			L"DL : ルートならドライブ/共有フォルダ一覧を表示\n"
			L"DP : ルートならドライブ選択メニューを表示\n");
	}
	else if (SameText(cmd, L"ToOppSameItem")) {
		params = L"\nNO : 反対側へ移動しない\n";
	}
	else if (contained_wd_i(L"ToParent|ToParentOnLeft|ToParentOnRight", cmd)) {
		params.sprintf(L"%s",
			L"\n"
			L"DL : ルートならドライブ/共有フォルダ一覧を表示\n"
			L"DP : ルートならドライブ選択メニューを表示\n");
	}
	else if (contained_wd_i(L"UnPack|UnPackToCurr", cmd)) {
		params.sprintf(L"%s",
			L"\n"
			L"CD : ディレクトリを作成してその中に\n"
			L"CD2 : ルートに複数の対象があったらディレクトリ作成\n"
			L"OW : 確認無しで上書き\n");
	}
	else if (SameText(cmd, L"UpdateFromArc")) {
		params = L"\nUN : 新しいアーカイブを探して更新\n";
	}
	else if (contained_wd_i(L"ViewIniFile|ViewLog", cmd)) {
		params = L"\nXW : 別ウィンドウで表示\n";
	}
	else if (SameText(cmd, L"WatchTail")) {
		params.sprintf(L"%s",
			L"\n"
			L"ST : 監視内容を表示\n"
			L"CC : カーソル位置ファイルの監視を中止\n"
			L"AC : すべての監視を中止\n");
	}
	if (SameText(cmd, L"WebMap")) {
		params = L"\nIN : 緯度,経度を入力\nM1 : 地図の選択(1～4)\nZ16 : ズームレベル(1～18)\n";
	}
	else if (SameText(cmd, L"WebSearch")) {
		params = L"\nCB : クリップボードの内容を検索\n";
		if (id_idx==0) params += L"FN : カーソル位置のファイル名を検索\n";
	}
	else if (SameText(cmd, L"WinMaximize")) {
		params = L"\nTN : 最大化/元に戻すのトグル切り替え\n";
	}
	else if (SameText(cmd, L"WinPos")) {
		params = L"\nL : 左位置\nT : 上位置\nR : 右位置\nB : 下位置\n";
	}
	else if (SameText(cmd, L"WorkList") && id_idx==0) {
		params = L"\nOP : 反対側で実行\nRL : 変更内容を破棄して読み込み直す\nDI : 無効な項目を一括削除\n";
	}
	else if (contained_wd_i(L"ZoomIn|ZoomOut", cmd)) {
		params = L"\n";
		for (int i=2; i<=12; i++) params.cat_sprintf(L"%u\n", i);
	}
	else if (contained_wd_i(L"Copy|Move|Delete|CompleteDelete", cmd)) {
		params = L"\nSO : 選択項目のみ処理\n";
		if (SameText(cmd, L"Copy")) {
			params.cat_sprintf(L"%s",
				L"OP : 反対側コピー先のカーソル位置を設定\nOP2 : コピー先のカーソル位置を逐次設定\n"
			 	L"TO : コピー先を入力\nSD : コピー先を参照\n"
				L"SS : カレントのサブディレクトリを選択\nSX : 任意のディレクトリを選択\n");
		}
		if (SameText(cmd, L"Move")) {
			params.cat_sprintf(L"%s",
				L"OP : 反対側移動先のカーソル位置を設定\nOP2 : 移動先のカーソル位置を逐次設定\n"
			 	L"TO : 移動先を入力\nSD : 移動先を参照\n"
				L"SS : カレントのサブディレクトリを選択\nSX : 任意のディレクトリを選択\n");
		}
		if (contained_wd_i(L"Copy|Move", cmd)) {
			params += L"PR : 同名時処理を事前に指定\nKT : ディレクトリのタイムスタンプを維持\n";
		}
	}
	//トグル動作コマンド
	else if (contained_wd_i(
		L"FileListOnly|HideSizeTime|LockTextPreview|MenuBar|MuteVolume|"
		L"ShowByteSize|ShowFKeyBar|ShowHideAtr|ShowIcon|ShowPreview|ShowProperty|ShowStatusBar|ShowSystemAtr|ShowTabBar|"
		L"PauseAllTask|Suspend|SyncLR|UseTrash|"
		L"BitmapView|CharInfo|CsvRecord|Highlight|HtmlToText|Inspector|ShowCR|ShowIndent|ShowLineNo|ShowRuby|ShowRuler|ShowTAB|"
		L"FixedLen|DoublePage|FullScreen|SubViewer|GrayScale|Histogram|Loupe|ShowGrid|ShowSeekBar|Sidebar|"
		L"Thumbnail|ThumbnailEx|WarnHighlight",
		cmd))
	{
		params = L"\nON : 表示/有効\nOFF : 非表示/無効/解除\n";
		if (SameText(cmd, L"ShowIcon")) {
			params += L"FD : 全表示/フォルダアイコンのみ表示\nAC : キャッシュをすべて削除\n";
		}
		else if (SameText(cmd, L"SubViewer")) {
			params += L"CB : クリップボードの内容を表示\n";
			params += L"LK : ロック/解除\nRL : 左に90度回転\nRR : 右に90度回転\nFH : 左右反転\nFV : 上下反転\n";
		}
		else if (SameText(cmd, L"HtmlToText")) {
			params += L"MD : Markdown記法に変換\nTX : 通常テキストに変換\n";
		}
	}
	//オプション設定
	else if (SameText(cmd, L"OptionDlg")) {
		params.sprintf(L"%s",
			L"\n"
			L"GN : 一般\n"
			L"G2 : 一般2\n"
			L"MO : マウス操作\n"
			L"DS : デザイン\n"
			L"FC : フォント・配色\n"
			L"TV : テキストビューア\n"
			L"IV : イメージビューア\n"
			L"ED : エディタ\n"
			L"KY : キー設定\n"
			L"KYO : キー設定(単独表示)\n"
			L"AC : 関連付け\n"
			L"XM : 追加メニュー\n"
			L"XT : 外部ツール\n"
			L"ST : 起動時\n"
			L"NT : 通知・確認・ヒント\n"
			L"CM : コマンド\n"
			L"EV : イベント\n");
	}

	p_list->BeginUpdate();
	try {
		p_list->Text = params;
		if (!cp && p_list->Count>0 && p_list->Strings[0].IsEmpty()) {
			p_list->Delete(0);
		}
	}
	__finally {
		p_list->EndUpdate();
	}
}

//---------------------------------------------------------------------------
//ファイル/ディレクトリ参照が必要か?
//---------------------------------------------------------------------------
bool need_RefDirFile(UnicodeString cmd)
{
	return contained_wd_i(
		L"CalcDirSize|CalcDirSizeAll|ChangeDir|ChangeOppDir|ContextMenu|CopyTo|DebugCmdFile|DistributionDlg|"
		L"ExeCommands|ExeMenuFile|FileEdit|FileRun|FindFileDlg|JumpTo|ListArchive|ListDuration|ListExpFunc|"
		L"ListTail|ListText|ListTree|LoadBgImage|LoadTabGroup|LoadResultList|LoadWorkList|MoveTo|OpenByApp|"
		L"OpenByExp|OpenByWin|OpenStandard|PropertyDlg|PlayList|TextViewer|SaveAsTabGroup|SelByList|SetColor|"
		L"SetFolderIcon|SubDirList|HelpCurWord|Restart",
		cmd);
}

//---------------------------------------------------------------------------
//コマンドパラメータから説明文字列を削除
//---------------------------------------------------------------------------
UnicodeString del_CmdDesc(UnicodeString cmd)
{
	UnicodeString prm = get_PrmStr(cmd);
	cmd = get_CmdStr(cmd);
	split_dsc(prm);
	if (!prm.IsEmpty()) cmd.cat_sprintf(L"_%s", prm.c_str());
	return cmd;
}

//---------------------------------------------------------------------------
//カーソルキーをコマンドに変換
//---------------------------------------------------------------------------
UnicodeString get_CsrKeyCmd(UnicodeString key_str)
{
	switch (idx_of_word_i(L"DOWN|UP|LEFT|RIGHT", key_str)) {
	case  0: return L"CursorDown";
	case  1: return L"CursorUp";
	case  2: return L"ToLeft";
	case  3: return L"ToRight";
	default: return EmptyStr;
	}
}
//---------------------------------------------------------------------------
