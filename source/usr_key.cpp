//----------------------------------------------------------------------//
//キーボード															//
//																		//
//----------------------------------------------------------------------//
#include "usr_key.h"

//---------------------------------------------------------------------------
UnicodeString	KeyStr_Shift = L"Shift+";
UnicodeString	KeyStr_Ctrl  = L"Ctrl+";
UnicodeString	KeyStr_Alt	 = L"Alt+";

int KeyboardMode = 0;	//0=自動認識/ 1=JP/ 2=US

namespace {
bool IsAlphaNumericVirtualKey(WORD key)
{
	return ((key>=L'0' && key<=L'9') || (key>=L'A' && key<=L'Z'));
}
}

//---------------------------------------------------------------------------
//キーリストの作成
//---------------------------------------------------------------------------
void make_KeyList(TStringList *lst)
{
	if (!lst) return;

	UnicodeString itmbuf;
	for (int i=0; i<26; i++) lst->Add(itmbuf.sprintf(L"%c", L'A' + i));	//英字
	for (int i=0; i<10; i++) lst->Add(itmbuf.sprintf(L"%c", L'0' + i));	//数字

	for (int i=0; i<12; i++) lst->Add(itmbuf.sprintf(L"F%d", i + 1));	//Fキー
	lst->Text += L"Del\nIns\nBkSp\nLeft\nRight\nUp\nDown\nPgUp\nPgDn\nHome\nEnd\nPause\nTab\nEsc\nEnter\nSpace\nApp\n";

	if (is_JpKeybd())
		lst->Text += L"-\n^\n\\\n@\n[\n;\n:\n]\n,\n.\n/\n＼\n";	//JP
	else
		lst->Text += L"`\n-\n＝\n[\n]\n\\\n;\n'\n,\n.\n/\n";		//US

	for (int i=0; i<10; i++) lst->Add(itmbuf.sprintf(L"10Key_%d", i));	//10キー
	lst->Text += L"10Key_*\n10Key_+\n10Key_-\n10Key_/\n10Key_.\n";
}
//---------------------------------------------------------------------------
void assign_KeyList(TComboBox *cp, 
	bool ins_empty,		//先頭に空項目を挿入	(default = false)
	bool keep_item)		//現在の選択項目を維持	(default = true)
{
	if (!cp) return;

	UnicodeString k = keep_item? cp->Text : EmptyStr;
	auto klst = std::make_unique<TStringList>();
	make_KeyList(klst.get());
	cp->LockDrawing();
	try {
		cp->Items->Assign(klst.get());
		if (ins_empty) cp->Items->Insert(0, EmptyStr);
		if (!k.IsEmpty()) cp->ItemIndex = cp->Items->IndexOf(k);
	}
	__finally {
		cp->UnlockDrawing();
	}
}

//---------------------------------------------------------------------------
//キーが押されているか?
//---------------------------------------------------------------------------
bool is_KeyDown(WORD key)
{
	if (!Application->Active) return false;
	return (HIBYTE(::GetAsyncKeyState(key)) != 0);
}
//---------------------------------------------------------------------------
//ダイアログキーか？
//---------------------------------------------------------------------------
bool is_DialogKey(WORD Key)
{
	return (Key==VK_LEFT || Key==VK_RIGHT || Key==VK_UP || Key==VK_DOWN ||
			Key==VK_PRIOR || Key==VK_NEXT || Key==VK_HOME || Key==VK_END || Key==VK_TAB);
}
//---------------------------------------------------------------------------
//0～9キーか?
//---------------------------------------------------------------------------
bool is_Num0to9(UnicodeString keystr)
{
	return (keystr.Length()==1 && CompareStr(keystr, L"0")>=0 && CompareStr(keystr, L"9")<=0);
}

//---------------------------------------------------------------------------
//WPARAM からシフト状態を取得
//---------------------------------------------------------------------------
int get_shift_from_wparam(WPARAM prm)
{
	int kmd = 0;
	int key = GET_KEYSTATE_WPARAM(prm);
	if (key & MK_CONTROL) kmd |= 1;
	if (key & MK_SHIFT)   kmd |= 2;
	return kmd;
}

//---------------------------------------------------------------------------
//日本語キーボードか?
//---------------------------------------------------------------------------
bool is_JpKeybd()
{
	if (KeyboardMode==1) return true;
	if (KeyboardMode==2) return false;
	return (::GetKeyboardType(0)==7);
}

//---------------------------------------------------------------------------
//キー・マウスバッファをクリア
//---------------------------------------------------------------------------
void ClearKeyBuff(
	bool key_only)	//true = キーバッファのみクリア (default = false)
{
	MSG msg;
	if (key_only) {
		do {
			Sleep(0);
		} while (::PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE));
	}
	else {
		do {
			Sleep(50);
		} while (
			::PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE) ||
			::PeekMessage(&msg, NULL, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE)
		);
	}
}

//---------------------------------------------------------------------------
//コントロールでキーを押す
//---------------------------------------------------------------------------
void perform_Key(TControl *cp, int key)
{
	if (!cp) return;

	cp->Perform(WM_KEYDOWN,	key, (NativeInt)0);
	cp->Perform(WM_KEYUP,	key, (NativeInt)0);
}
//---------------------------------------------------------------------------
void perform_Key_RETURN(TControl *cp)
{
	perform_Key(cp, VK_RETURN);
}

//---------------------------------------------------------------------------
//シフト状態を取得
//---------------------------------------------------------------------------
TShiftState get_Shift()
{
	TShiftState shift;
	if (Application->Active) {
		if (HIBYTE(::GetAsyncKeyState(VK_SHIFT)))	shift << ssShift;
		if (HIBYTE(::GetAsyncKeyState(VK_CONTROL)))	shift << ssCtrl;
		if (HIBYTE(::GetAsyncKeyState(VK_MENU)))	shift << ssAlt;
	}
	return shift;
}

//---------------------------------------------------------------------------
//シフト状態を文字列に
//---------------------------------------------------------------------------
UnicodeString get_ShiftStr(TShiftState Shift)
{
	UnicodeString sftstr;
	if (Shift.Contains(ssShift)) sftstr += KeyStr_Shift;
	if (Shift.Contains(ssCtrl))  sftstr += KeyStr_Ctrl;
	if (Shift.Contains(ssAlt))   sftstr += KeyStr_Alt;
	return  sftstr;
}

//---------------------------------------------------------------------------
//キーを文字列に変換
//  JP/USキーボード対応
//---------------------------------------------------------------------------
UnicodeString get_KeyStr(WORD Key)
{
	UnicodeString keystr;

	switch (Key) {
	case VK_RETURN: 	keystr = L"ENTER";	break;
	case VK_ESCAPE: 	keystr = L"ESC";	break;
	case VK_PAUSE:  	keystr = L"PAUSE";	break;
	case VK_SPACE:  	keystr = L"SPACE";	break;
	case VK_TAB:		keystr = L"TAB";	break;
	case VK_LEFT:   	keystr = L"LEFT";	break;
	case VK_RIGHT:  	keystr = L"RIGHT";	break;
	case VK_DOWN:		keystr = L"DOWN";	break;
	case VK_UP:			keystr = L"UP";		break;
	case VK_PRIOR:		keystr = L"PGUP";	break;
	case VK_NEXT:		keystr = L"PGDN";	break;
	case VK_HOME:		keystr = L"HOME";	break;
	case VK_END:		keystr = L"END";	break;
	case VK_INSERT:		keystr = L"INS";	break;
	case VK_DELETE: 	keystr = L"DEL";	break;
	case VK_BACK: 		keystr = L"BKSP";	break;
	case VK_F1:			keystr = L"F1";		break;
	case VK_F2:			keystr = L"F2";		break;
	case VK_F3:			keystr = L"F3";		break;
	case VK_F4:			keystr = L"F4";		break;
	case VK_F5:			keystr = L"F5";		break;
	case VK_F6:			keystr = L"F6";		break;
	case VK_F7:			keystr = L"F7";		break;
	case VK_F8:			keystr = L"F8";		break;
	case VK_F9:			keystr = L"F9";		break;
	case VK_F10:		keystr = L"F10";	break;
	case VK_F11:		keystr = L"F11";	break;
	case VK_F12:		keystr = L"F12";	break;
	case VK_APPS:		keystr = L"APP";	break;
	case VK_OEM_1:		keystr = is_JpKeybd()? L":" : L";"; break;
	case VK_OEM_2:		keystr = L"/";		break;
	case VK_OEM_3:		keystr = is_JpKeybd()? L"@" : L"`"; break;
	case VK_OEM_4:		keystr = L"[";		break;
	case VK_OEM_5:		keystr = L"\\";		break;
	case VK_OEM_6:		keystr = L"]";		break;
	case VK_OEM_MINUS:  keystr = L"-";		break;
	case VK_OEM_PLUS:   keystr = is_JpKeybd()? L";" : L"＝"; break;
	case VK_OEM_COMMA:  keystr = L",";		break;
	case VK_OEM_PERIOD: keystr = L".";		break;
	case VK_OEM_102:    keystr = L"＼";		break;

	case VK_NUMPAD0:	keystr = L"10Key_0";	break;
	case VK_NUMPAD1:	keystr = L"10Key_1";	break;
	case VK_NUMPAD2:	keystr = L"10Key_2";	break;
	case VK_NUMPAD3:	keystr = L"10Key_3";	break;
	case VK_NUMPAD4:	keystr = L"10Key_4";	break;
	case VK_NUMPAD5:	keystr = L"10Key_5";	break;
	case VK_NUMPAD6:	keystr = L"10Key_6";	break;
	case VK_NUMPAD7:	keystr = L"10Key_7";	break;
	case VK_NUMPAD8:	keystr = L"10Key_8";	break;
	case VK_NUMPAD9:	keystr = L"10Key_9";	break;
	case VK_MULTIPLY:	keystr = L"10Key_*";	break;
	case VK_ADD:		keystr = L"10Key_+";	break;
	case VK_SUBTRACT:	keystr = L"10Key_-";	break;
	case VK_DIVIDE:		keystr = L"10Key_/";	break;
	case VK_DECIMAL:	keystr = L"10Key_.";	break;
	case VK_OEM_7:	  	keystr = is_JpKeybd()? L"^" : L"'"; break;

	default:
		if (IsAlphaNumericVirtualKey(Key)) keystr = WideChar(Key); else keystr = EmptyStr;
	}

	return  keystr;
}
//---------------------------------------------------------------------------
//キーとシフト状態を文字列に
//---------------------------------------------------------------------------
UnicodeString get_KeyStr(WORD Key, TShiftState Shift)
{
	UnicodeString keystr = get_KeyStr(Key);
	return !keystr.IsEmpty()? get_ShiftStr(Shift) + keystr : EmptyStr;
}

//---------------------------------------------------------------------------
//キーを英数文字列に変換 (テンキー対応)
//  戻り値: 英数文字でない場合は EmptyStr
//---------------------------------------------------------------------------
UnicodeString get_AlNumChar(WORD Key)
{
	UnicodeString keystr;

	switch (Key) {
	case VK_NUMPAD0: keystr = L"0";	break;
	case VK_NUMPAD1: keystr = L"1";	break;
	case VK_NUMPAD2: keystr = L"2";	break;
	case VK_NUMPAD3: keystr = L"3";	break;
	case VK_NUMPAD4: keystr = L"4";	break;
	case VK_NUMPAD5: keystr = L"5";	break;
	case VK_NUMPAD6: keystr = L"6";	break;
	case VK_NUMPAD7: keystr = L"7";	break;
	case VK_NUMPAD8: keystr = L"8";	break;
	case VK_NUMPAD9: keystr = L"9";	break;
	default:
		if (IsAlphaNumericVirtualKey(Key)) keystr = WideChar(Key); else keystr = EmptyStr;
	}

	return keystr;
}

//---------------------------------------------------------------------------
//キー入力待ち
//---------------------------------------------------------------------------
UnicodeString WaitForKey()
{
	int Key = 0;

	while (Key==0) {
		if (!Application->Active) Application->ProcessMessages();
		MSG msg;
		if (::PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE) && msg.message==WM_KEYUP) Key = msg.wParam;
		if (Key==0) Sleep(10);
	}

	return get_KeyStr(Key);
}
//---------------------------------------------------------------------------
