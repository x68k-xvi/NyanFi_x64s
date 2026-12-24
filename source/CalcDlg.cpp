//----------------------------------------------------------------------//
// NyanFi																//
//  電卓																//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "CalcDlg.h"
#include <limits>

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TCalculator *Calculator = nullptr;

bool Calculating = false;	//計算中

//---------------------------------------------------------------------------
//ユーザーによる算術エラーハンドラ
//  計算中はエラーを抑止
//---------------------------------------------------------------------------
int _matherrl(struct _exceptionl *e)
{
	return Calculating? 1 : 0;
}

//---------------------------------------------------------------------------
//TCalculator クラス
//---------------------------------------------------------------------------
__fastcall TCalculator::TCalculator(TComponent* Owner)
	: TForm(Owner),
	  ConstList(std::make_unique<TStringList>()),
	  FuncList(std::make_unique<TStringList>())
{
}
//---------------------------------------------------------------------------
void __fastcall TCalculator::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);

	DefConstCount = 0;

	LineEdit->Tag	  = EDTAG_NO_CALC;
	HistComboBox->Tag = CBTAG_HISTORY | CBTAG_NO_CALC;

	AngleMode = 0;
	KommaFlag = false;
	isError   = false;
	ErrMsg	  = EmptyStr;

	OutDigit  = 18;

	InitialLine = EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TCalculator::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	set_ComboBox_AutoComp(this);

	CloseIME(Handle);

	IniFile->LoadPosInfo(this, DialogCenter);

	CalcFont->Color = get_TextColor();
	AssignScaledFont(LineEdit, CalcFont);
	AssignScaledFont(HistComboBox, CalcFont);
	setup_ToolBar(ToolBar1);

	int hi = LineEdit->Height + HistComboBox->Height + ToolBar1->Height;
	Constraints->MinHeight = hi + Height - ClientHeight;
	Constraints->MaxHeight = hi + Height - ClientHeight;

	IniFile->LoadComboBoxItems(HistComboBox, L"CalculatorHistory");
	AngleMode = IniFile->ReadIntGen(L"CalculatorAngMode", 0);
	InitUsrDef();

	SetLineEdit(InitialLine);

	KommaFlag = false;
	isError   = false;
	ErrMsg	  = EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TCalculator::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	IniFile->WriteIntGen(L"CalculatorAngMode",	AngleMode);
	IniFile->SaveComboBoxItems(HistComboBox, L"CalculatorHistory");

	InitialLine = EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TCalculator::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
//ユーザ定義の初期化
//---------------------------------------------------------------------------
void __fastcall TCalculator::InitUsrDef()
{
	//関数
	auto def_file = std::make_unique<UsrIniFile>(ExePath + CALC_INI_FILE);
	def_file->ReadSection(L"Function", FuncList.get());

	//定数
	ConstList->Text =
		L"pi=3.14159265358979323846	円周率\n"
		L"e=2.71828182845904523536	自然対数の底\n"
		L"c=299792458	真空中の光速度 [m*sec^-1]\n"
		L"g=9.80665	重力加速度 [m/sec^2]\n"
		L"h=6.6260755E-34	プランク定数 [Js]\n"
		L"ec=1.60217733E-19	素電荷 [C]\n"
		L"u0=1.25663706E-6	真空の透磁率 [H/m]\n"
		L"e0=8.85418782E-12	真空の誘電率 [F/m]\n"
		L"k=1.380658E-23	ボルツマン定数 [J/K]\n"
		L"NA=6.0221367E+23	アボガドロ定数[1/mol]\n"
		L"Now=hh:nn:ss	現在時刻\n";
	DefConstCount = ConstList->Count;

	auto c_lst = std::make_unique<TStringList>();
	def_file->ReadSection(L"Constant", c_lst.get());
	ConstList->AddStrings(c_lst.get());

	HideDefConst = def_file->ReadBool(L"Option", L"HideDefConst");
}

//---------------------------------------------------------------------------
//文字列が hh:nn[:ss] 形式か?
//---------------------------------------------------------------------------
bool __fastcall TCalculator::IsTimeStr(UnicodeString s)
{
	static TRegEx time_regex(
		L"^(\\+|-)?(\\d+(:[0-5][0-9]){1,2}|Now)$",
		TRegExOptions() << roIgnoreCase << roCompiled);
	return time_regex.IsMatch(s);
}
//---------------------------------------------------------------------------
//文字列が16進数か?
//---------------------------------------------------------------------------
bool __fastcall TCalculator::IsHexStr(UnicodeString s)
{
	static TRegEx hex_regex(
		L"^0x[0-9a-f]+$", TRegExOptions() << roIgnoreCase << roCompiled);
	return hex_regex.IsMatch(s);
}
//---------------------------------------------------------------------------
//文字列が16進/10進整数か?
//---------------------------------------------------------------------------
bool __fastcall TCalculator::IsHexOrInt(UnicodeString s)
{
	static TRegEx hex_or_int_regex(
		L"^((0x[0-9a-f]+)|((\\+|-)?[0-9][0-9,]*))$",
		TRegExOptions() << roIgnoreCase << roCompiled);
	return hex_or_int_regex.IsMatch(s);
}

//---------------------------------------------------------------------------
//long double が整数か?
//---------------------------------------------------------------------------
bool __fastcall TCalculator::DoubleIsInt(long double v, long double &ip)
{
	return (modfl(v, &ip)==0 && ip>=_I64_MIN && ip<-static_cast<long double>(_I64_MIN));
}
//---------------------------------------------------------------------------
bool __fastcall TCalculator::DoubleIsInt(long double v)
{
	long double ip;
	return (modfl(v, &ip)==0 && ip>=_I64_MIN && ip<-static_cast<long double>(_I64_MIN));
}

//---------------------------------------------------------------------------
//long double 値を文字列に変換
//---------------------------------------------------------------------------
UnicodeString __fastcall TCalculator::LongDoubleToStr(
	long double v,	//値
	bool is_x,		//16進表記	(default = false)
	bool is_t,		//時間		(default = false)
	bool is_ans)	//結果用に2桁減らす	(default = false)
{
	UnicodeString ret_str;

	long double ip;
	if (DoubleIsInt(v, ip)) {
		if (KommaFlag) {
			ret_str = FormatFloat(L",0", ip);
		}
		else if (is_x) {
			ret_str.sprintf(L"0x%llx", (__int64)ip);
		}
		else if (is_t) {
			bool neg = (ip<0);
			unsigned __int64 ss = neg? (unsigned __int64)(-(ip + 1)) + 1 : (unsigned __int64)ip;
			unsigned __int64 hh = ss/3600;  ss -= hh*3600;
			unsigned __int64 mm = ss/60;	  ss -= mm*60;
			ret_str.sprintf(neg? L"-%llu:%02llu:%02llu" : L"%llu:%02llu:%02llu", hh, mm, ss);
		}
		else {
			ret_str.sprintf(L"%lld", (__int64)ip);
		}
	}
	else {
		ret_str.sprintf(L"%.*LG", OutDigit - (is_ans? 2 : 0), v);
	}

	return ret_str;
}

//---------------------------------------------------------------------------
//数値文字列の評価
//！エラー時にサイレント例外送出
//---------------------------------------------------------------------------
long double __fastcall TCalculator::EvalNumStr(UnicodeString s)
{
	long double v = 0;

	try {
		//定数を解決
		UnicodeString c = ConstList->Values[s];
		if (!c.IsEmpty()) {
			s = get_pre_tab(c);
			if (SameText(s, L"hh:nn:ss")) s = FormatDateTime(L"hh:nn:ss", Now());
		}
		s = ReplaceStr(s, L",", L"");

		//16進数
		if (IsHexStr(s)) {
			v = (long double)StrToInt64(s);
		}
		//時間(ms)
		else if (IsTimeStr(s)) {
			bool neg = remove_top_s(s, L'-');
			remove_top_s(s, L'+');
			if (SameText(s, L"Now")) {
				s = FormatDateTime(L"hh:nn:ss", Now());
			}
			int hh = split_tkn(s, L':').ToInt();
			int mm = split_tkn(s, L':').ToInt();
			int ss = s.IsEmpty()? 0 : s.ToInt();
			v = (long double)hh*3600 + mm * 60 + ss;
			if (neg) v = -v;
		}
		//その他
		else {
			bool is_fct = remove_end_s(s, L'!');
			wchar_t *topptr = s.c_str();
			wchar_t *endptr;
			v = wcstold(topptr, &endptr);
			if ((topptr += s.Length()) != endptr) Abort();
			if (is_IllegalVal(v)) Abort();

			//階乗
			if (is_fct) {
				long double ip;
				if (!DoubleIsInt(v, ip)) Abort();
				if (ip<0 || ip>1754) Abort();
				int n = (int)ip;
				if (n==0) {
					v = 1;
				}
				else {
					v = n;
					for (int i=1; i<n-1; i++) {
						v *= (n - i);
						if (IsInfinite(v)) Abort();
					}
				}
			}
		}
	}
	catch (...) {
		ErrMsg = L"異常値またはオーバーフロー";
		Abort();
	}

	return v;
}

//---------------------------------------------------------------------------
//関数の評価
//！エラー時にサイレント例外送出
//---------------------------------------------------------------------------
long double __fastcall TCalculator::EvalFunc(UnicodeString s)
{
	UnicodeString buf = Trim(s);

	long double sig = remove_top_s(buf, L'-')? -1.0 : 1.0;
	remove_top_s(buf, L'+');

	long double ans = 0;

	try {
		int p =buf.Pos(L' ');
		if (p>0) {
			UnicodeString func = get_tkn(buf, L' ');
			long double   regA = EvalNumStr(Trim(get_tkn_r(buf, L' ')));

			bool handled = true;
			//三角関数
			if (contained_wd_i(L"SIN|COS|TAN", func)) {
				regA = (AngleMode==0)? regA/180*M_PI : (AngleMode==2)? regA /200*M_PI : regA;
				if		(SameText(func, L"SIN")) ans = sinl(regA);
				else if (SameText(func, L"COS")) ans = cosl(regA);
				else if (SameText(func, L"TAN")) ans = tanl(regA);
				else handled = false;
			}
			else if (contained_wd_i(L"ASIN|ACOS|ATAN", func)) {
				if		(SameText(func, L"ASIN")) ans = asinl(regA);
				else if (SameText(func, L"ACOS")) ans = acosl(regA);
				else if (SameText(func, L"ATAN")) ans = atanl(regA);
				else handled = false;
				ans = (AngleMode==0)? ans/M_PI*180 : (AngleMode==2)? ans/M_PI*100 : ans;
			}
			//双曲線関数
			else if (SameText(func ,L"SINH")) ans = sinhl(regA);
			else if (SameText(func ,L"COSH")) ans = coshl(regA);
			else if (SameText(func ,L"TANH")) ans = tanhl(regA);
			//対数
			else if (SameText(func, L"LN"))  ans = logl(regA);
			else if (SameText(func, L"LOG")) ans = log10l(regA);
			//その他
			else if (SameText(func, L"ABS"))   ans = fabsl(regA);
			else if (SameText(func, L"CEIL"))  ans = Ceil(regA);
			else if (SameText(func, L"FLOOR")) ans = Floor(regA);
			else handled = false;

			if (!handled) {
				ErrMsg = L"不明な関数";  Abort();
			}
			else if (is_IllegalVal(ans)) {
				ErrMsg = L"異常値またはオーバーフロー";  Abort();
			}
		}
		else {
			//階乗の事前チェック
			if (EndsStr(L'!', s) && sig==-1) {
				ErrMsg = L"定義域エラー";  Abort();
			}
			ans = EvalNumStr(buf);
		}
	}
	catch (...) {
		isError = true;
		Abort();
	}

	return sig * ans;
}

//---------------------------------------------------------------------------
//指定位置の演算項目を評価
//！エラー時にサイレント例外送出
//---------------------------------------------------------------------------
void __fastcall TCalculator::EvalOpeItem(
	TStringList *o_lst,		//演算子リスト
	TStringList *m_lst,		//メモリリスト
	int p)					//演算位置
{
	if (p>=o_lst->Count) Abort();
	if (o_lst->Strings[p].IsEmpty()) Abort();

	int q = -1;
	for (int i=p-1; i>=0; i--) {
		if (!o_lst->Strings[i].IsEmpty()) {
			q = i; break;
		}
	}

	if (q==-1) Abort();
	if (p>=m_lst->Count || q>=m_lst->Count) Abort();

	long double  regA = EvalFunc(m_lst->Strings[q]);
	long double  regB = EvalFunc(m_lst->Strings[p]);
	UnicodeString ope = o_lst->Strings[p];
	long double   ans = 0;

	bool is_tA = IsTimeStr(m_lst->Strings[q]);
	bool is_tB = IsTimeStr(m_lst->Strings[p]);
	bool is_t  = false;

	try {
		if (SameStr(ope, L"+")) {
			ans  = regA + regB;
			is_t = is_tA || is_tB;
		}
		else if (SameStr(ope, L"-")) {
			ans = regA - regB;
			is_t = is_tA || is_tB;
		}
		else if (SameStr(ope, L"*")) {
			ans = regA * regB;
			is_t = (is_tA && !is_tB) || (!is_tA && is_tB);
		}
		else if (SameStr(ope, L"/")) {
			if (regB==0) {
				ErrMsg = L"0による割り算";  Abort();
			}
			ans = regA / regB;
			is_t = is_tA && !is_tB;
		}
		else if (SameStr(ope, L"%")) {
			if (regB==0) {
				ErrMsg = L"0による割り算";  Abort();
			}
			ans = fmodl(regA, regB);
		}
		else if (SameStr(ope, L"^")) {
			if ((regA<0 && !DoubleIsInt(regB)) || (regA==0 && regB<=0)) {
				ErrMsg = L"定義域エラー";  Abort();
			}
			ans = powl(regA, regB);
		}
		else if (ope.IsDelimiter(L"&|＾ＧＬ", 1)) {
			long double ipA, ipB;
			if (!DoubleIsInt(regA, ipA) || !DoubleIsInt(regB, ipB)) {
				ErrMsg = L"値が整数でないかオーバーフロー";  Abort();
			}
			if (ipA<-std::numeric_limits<int>::max() || ipA>std::numeric_limits<int>::max()
			 || ipB<-std::numeric_limits<int>::max() || ipB>std::numeric_limits<int>::max()) {
				ErrMsg = L"値が整数でないかオーバーフロー";  Abort();
			}
			int iA = (int)ipA;
			int iB = (int)ipB;
			//最大公約数/最小公倍数
			if (SameStr(ope, L"Ｇ") || SameStr(ope, L"Ｌ")) {
				if (iA==0 || iB==0) {
					ErrMsg = L"定義域エラー";  Abort();
				}
				//ユークリッドの互除法
				int a = abs(iA); int b = abs(iB);
				if (a<b) std::swap(a, b);
				for (;;) {
					int r = a%b;
					if (r==0) break;
					a = b; b = r;
				}
				ans = b;	//GCD

				if (SameStr(ope, L"Ｌ")) ans = ((long double)iA * iB)/ans;	//LCM
			}
			//ビット演算
			else {
				ans = SameStr(ope, L"&")? (iA & iB) : SameStr(ope, L"＾")? (iA ^ iB) : (iA | iB);
			}
		}

		if (is_IllegalVal(ans)) {
			ErrMsg = L"異常値またはオーバーフロー";  Abort();
		}

		//秒未満は四捨五入
		if (is_t) ans = (ans>=0.0)? Floor(ans + 0.5) : -Floor(-ans + 0.5);
	}
	catch (...) {
		Abort();
	}

	m_lst->Strings[q] = LongDoubleToStr(ans,
							IsHexStr(m_lst->Strings[q]) && IsHexStr(m_lst->Strings[p]), is_t);
	m_lst->Delete(p);
	o_lst->Delete(p);
}

//---------------------------------------------------------------------------
//部分式の評価
//---------------------------------------------------------------------------
UnicodeString __fastcall TCalculator::EvalExpr(UnicodeString s)
{
	//式を演算項目に分解
	auto ope_lst = std::make_unique<TStringList>();
	auto mem_lst = std::make_unique<TStringList>();
	ope_lst->Add(L"+");	//これはダミーで使われない

	UnicodeString lbuf = Trim(s);
	UnicodeString mbuf;
	int flag = 0;
	for (int i=1; i<=lbuf.Length(); i++) {
		WideChar c = lbuf[i];

		if (flag==0) {
			if (c!=L' ') {
				mbuf = c;
				flag = 1;
			}
		}
		else if (flag==1) {
			if (UnicodeString(L"+-").Pos(c)) {
				UnicodeString tmp = Trim(mbuf);
				if (StartsStr(L"+", tmp) || StartsStr(L"-", tmp)) tmp = Trim(tmp.Delete(1, 1));

				if (contained_wd_i(L"SIN|COS|TAN|ASIN|ACOS|ATAN|SINH|COSH|TANH|LOG|LN|ABS|CEIL|FLOOR", tmp)) {
					flag = 2;
				}
				else {
					int n = tmp.Length();
					if (n>1 && EndsText(L"E", tmp) && iswdigit(tmp[n - 1])) flag = 2;
				}

				if (flag==2) {
					mbuf += c;
					flag = 1;
				}
				else {
					mem_lst->Add(Trim(mbuf)); ope_lst->Add(c); mbuf = EmptyStr;
					flag = 0;
				}
			}
			else if (UnicodeString(L"*/%^&＾|ＧＬ").Pos(c)) {
				mem_lst->Add(Trim(mbuf)); ope_lst->Add(c); mbuf = EmptyStr;
				flag = 0;
			}
			else {
				mbuf += c;
			}
		}
	}

	if (!mbuf.IsEmpty()) mem_lst->Add(Trim(mbuf));

	//計算
	UnicodeString ret_str;
	try {
		if (mem_lst->Count<ope_lst->Count) Abort();

		for (;;) {
			//結果
			if (mem_lst->Count==1) {
				UnicodeString mem = mem_lst->Strings[0];
				if (IsHexStr(mem) || IsTimeStr(mem))
					ret_str = mem;
				else
					ret_str = LongDoubleToStr(EvalFunc(mem), false, false, true);
				break;
			}
			//左側から優先順位に従って計算
			else {
				// ^
				for (int i=1; i<ope_lst->Count; i++)
					if (ContainsStr(L"^", ope_lst->Strings[i]))  EvalOpeItem(ope_lst.get(), mem_lst.get(), i);
				// * / %
				for (int i=1; i<ope_lst->Count; i++)
					if (ContainsStr(L"*/%", ope_lst->Strings[i])) EvalOpeItem(ope_lst.get(), mem_lst.get(), i);
				// + -
				for (int i=1; i<ope_lst->Count; i++)
					if (ContainsStr(L"*+-", ope_lst->Strings[i])) EvalOpeItem(ope_lst.get(), mem_lst.get(), i);
				// &
				for (int i=1; i<ope_lst->Count; i++)
					if (ContainsStr(L"&", ope_lst->Strings[i])) EvalOpeItem(ope_lst.get(), mem_lst.get(), i);
				// xor
				for (int i=1; i<ope_lst->Count; i++)
					if (ContainsStr(L"＾", ope_lst->Strings[i])) EvalOpeItem(ope_lst.get(), mem_lst.get(), i);
				// |
				for (int i=1; i<ope_lst->Count; i++)
					if (ContainsStr(L"|", ope_lst->Strings[i])) EvalOpeItem(ope_lst.get(), mem_lst.get(), i);
				// gcd, lcm
				for (int i=1; i<ope_lst->Count; i++)
					if (ContainsStr(L"ＧＬ", ope_lst->Strings[i])) EvalOpeItem(ope_lst.get(), mem_lst.get(), i);
			}
		}
	}
	catch (...) {
		isError = true;
		ret_str = EmptyStr;
	}

	return ret_str;
}

//---------------------------------------------------------------------------
//計算行の評価
//---------------------------------------------------------------------------
UnicodeString __fastcall TCalculator::EvalLine(UnicodeString s)
{
	UnicodeString lbuf = Trim(s);

	TRegExOptions opt;  opt<<roIgnoreCase;
	lbuf = TRegEx::Replace(lbuf, L"\\b([a-z]\\w*)\\(", L"\\1 (", opt);

	while (!isError) {
		//一番内側の括弧
		TMatch mt = TRegEx::Match(lbuf, L"\\([^()]+\\)");
		if (mt.Success) {
			int idx = mt.Index;
			int len = mt.Length;
			UnicodeString ebuf = mt.Value;
			ebuf = EvalLine(ebuf.SubString(2, len - 2));
			UnicodeString rbuf;
			if (idx>1) {
				rbuf = lbuf.SubString(1, idx - 1);
				lbuf.Delete(1, idx - 1);
			}
			lbuf = Trim(rbuf + ebuf + lbuf.Delete(1, len));
		}
		//括弧無し
		else {
			if (lbuf.Pos(L'(') || lbuf.Pos(L')')) {
				ErrMsg  = L"不正な括弧";
				isError = true;
			}
			else {
				lbuf = EvalExpr(lbuf);
			}
			break;
		}
	}

	if (isError) lbuf = EmptyStr;

	return lbuf;
}

//---------------------------------------------------------------------------
//式を計算
//---------------------------------------------------------------------------
void __fastcall TCalculator::CalcLine(
	UnicodeString s,	//計算式
	bool use_cb)		//クリップボードを介して実行
{
	s = SetLineStr(s);

	UnicodeString exline = s;
	exline = Trim(get_tkn(exline, L'='));

	InitUsrDef();

	//ユーザ定義関数の展開
	try {
		for (int i=0; i<FuncList->Count; i++) {
			UnicodeString fnc = FuncList->Names[i];
			UnicodeString def = get_pre_tab(FuncList->ValueFromIndex[i]);

			TStringDynArray p_lst = SplitString(get_in_paren(fnc), L",");
			if (p_lst.Length==0) TextAbort(L"関数の引数が未定義");

			fnc = get_tkn(fnc, L'(') + L"(";
			if (pos_i(fnc, def)) TextAbort(L"不正な関数定義");

			for (;;) {
				int p0 = pos_i(fnc, exline);  if (p0==0) break;

				//関数部分を抽出
				int lvl = 1;
				int p1 = p0 + fnc.Length();
				UnicodeString fstr = fnc;
				UnicodeString pstr;
				while (p1<=exline.Length()) {
					WideChar c = exline[p1];
					fstr.cat_sprintf(L"%c", c);
					if (c==L'(') {
						lvl++;
					}
					else if (c==L')') {
						lvl--;
						if (lvl==0) break;
					}
					pstr.cat_sprintf(L"%c", c);
					p1++;
				}
				if (lvl!=0) TextAbort(L"不正な括弧");

				//関数部分から引数部分を抽出
				auto q_lst = std::make_unique<TStringList>();
				lvl = 0;
				UnicodeString pbuf;
				for (int j=1; j<=pstr.Length(); j++) {
					WideChar c = pstr[j];
					if (c==L',' && lvl==0) {
						q_lst->Add(pbuf);
						pbuf = EmptyStr;
					}
					else {
						if (c==L'(') lvl++; else if (c==L')') lvl--;
						pbuf.cat_sprintf(L"%c", c);
					}
				}
				if (!pbuf.IsEmpty()) q_lst->Add(pbuf);

				if (p_lst.Length!=q_lst->Count) TextAbort(L"引数が不一致");

				//関数定義に因数部分を設定
				UnicodeString dbuf = def;
				for (int j=0; j<q_lst->Count; j++) {
					dbuf = ReplaceText(dbuf, p_lst[j], L"(" + q_lst->Strings[j] + L")");
				}

				//関数部分の置換
				exline = ReplaceText(exline, fstr, L"(" + dbuf + L")");
			}
		}
	}
	catch (EAbort &e) {
		ShowError(e.Message.c_str());
		return;
	}

	//演算子を1文字に内部置換
	exline = ReplaceText(exline, L" AND ", L"&");
	exline = ReplaceText(exline, L" XOR ", L"＾");
	exline = ReplaceText(exline, L" OR ", L"|");
	exline = ReplaceText(exline, L" GCD ", L"Ｇ");
	exline = ReplaceText(exline, L" LCM ", L"Ｌ");

	//カンマの除去
	KommaFlag = (exline.Pos(L',')>0);
	exline = ReplaceStr(exline, L",", L"");

	UnicodeString answer;

	//浮動小数点例外を一時的にマスク
	TFPUExceptionMask orgMask = GetExceptionMask();
	TFPUExceptionMask tmpMask;
	tmpMask<<exInvalidOp<<exDenormalized<<exZeroDivide<<exOverflow<<exUnderflow<<exPrecision;
	SetExceptionMask(tmpMask);

	{
		struct TCalculationStateRestore {
			TFPUExceptionMask Mask;
			~TCalculationStateRestore() {
				Calculating = false;
				SetExceptionMask(Mask);
			}
		} calculationStateRestore = { orgMask };
		Calculating = true;
		isError = false;
		try {
			if (TRegEx::IsMatch(exline, L"[^\\-^+*/%&＾|ＧＬ:()!,.\\w\\s]")) {
				ErrMsg = L"不正な文字";
				Abort();
			}

			//現在時刻
			if (SameText(exline, L"Now"))
				answer = FormatDateTime(L"hh:nn:ss", Now());
			//単独の整数 (16進/10進変換)
			else if (IsHexOrInt(exline))
				answer = LongDoubleToStr(EvalNumStr(exline), !IsHexStr(exline));
			//単独の時間 (秒に変換)
			else if (IsTimeStr(exline))
				answer = LongDoubleToStr(EvalNumStr(exline));
			//式
			else
				answer = EvalLine(exline);
		}
		catch (...) {
			isError = true;
		}
	}

	//結果表示
	if (!isError) {
		if (use_cb) {
			OutputLine = answer;
		}
		else {
			add_ComboBox_history(HistComboBox,
				Trim(get_tkn(s, L'=')).cat_sprintf(L" = %s", answer.c_str()));
			SetLineEdit(answer);
		}
	}
	//エラー表示
	else {
		if (use_cb) {
			if (ErrMsg.IsEmpty()) ErrMsg = L"入力内容の誤り";
			OutputLine.sprintf(L"ERR: %s [%s]", ErrMsg.c_str(), s.c_str());
		}
		else {
			ShowError();
		}
	}
}

//---------------------------------------------------------------------------
//入力行を設定(複数行なら + で連結)
//---------------------------------------------------------------------------
UnicodeString __fastcall TCalculator::SetLineStr(UnicodeString s)
{
	//複数行の場合 + で連結
	auto lst = std::make_unique<TStringList>();
	lst->Text = s;
	if (lst->Count>1) {
		s = EmptyStr;
		for (int i=0; i<lst->Count; i++) {
			UnicodeString lbuf = exclude_quot(trim_ex(lst->Strings[i]));
			if (lbuf.IsEmpty()) continue;
			if (s.IsEmpty())
				s = lbuf;
			else
				s.cat_sprintf(L"+%s", Trim(lbuf).c_str());
		}
	}
	else {
		s = exclude_quot(trim_ex(s));
	}
	return s;
}

//---------------------------------------------------------------------------
//入力欄の設定
//---------------------------------------------------------------------------
void __fastcall TCalculator::SetLineEdit(UnicodeString s)
{
	LineEdit->SetFocus();
	LineEdit->Text = SetLineStr(s);
	if (!s.IsEmpty()) LineEdit->SelStart = s.Length();
}

//---------------------------------------------------------------------------
//エラーを表示
//---------------------------------------------------------------------------
void __fastcall TCalculator::ShowError(_TCHAR *msg)
{
	UnicodeString s = msg;
	if (s.IsEmpty()) s = ErrMsg;
	if (s.IsEmpty()) s = L"入力内容の誤り";

	if (LineEdit->Focused()) {
		UnicodeString lbuf = LineEdit->Text;
		LineEdit->Color = col_bgWarn;
		LineEdit->Text	= s;
		LineEdit->Repaint();
		Sleep(1000);
		LineEdit->Color = get_WinColor();
		LineEdit->Text	= lbuf;
		LineEdit->SelStart = lbuf.Length();
	}
	else if (HistComboBox->Focused()) {
		UnicodeString lbuf = HistComboBox->Text;
		HistComboBox->Color = col_bgWarn;
		HistComboBox->Text	= s;
		HistComboBox->Repaint();
		Sleep(1000);
		HistComboBox->Color = get_WinColor();
		HistComboBox->Text	= lbuf;
		HistComboBox->SelStart = lbuf.Length();
	}

	ErrMsg = EmptyStr;
}

//---------------------------------------------------------------------------
//計算式に文字列を追加
//---------------------------------------------------------------------------
void __fastcall TCalculator::AppendToLine(UnicodeString s)
{
	int p = s.Pos(L'(');
	if (p>0) p = s.Length() - p;

	if (HistComboBox->Focused()) {
		s = HistComboBox->Text + s;
		HistComboBox->Text	   = s;
		HistComboBox->SelStart = s.Length() - p;
	}
	else {
		s = LineEdit->Text + s;
		LineEdit->Text	   = s;
		LineEdit->SelStart = s.Length() - p;
	}
}

//---------------------------------------------------------------------------
//入力欄でのキー操作
//---------------------------------------------------------------------------
void __fastcall TCalculator::LineEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	if (contained_wd_i(KeysStr_CsrDown, KeyStr)) KeyStr = L"DOWN";

	bool handled = true;
	if		(equal_ENTER(KeyStr))		CalcLine(Trim(LineEdit->Text));
	else if (SameText(KeyStr, L"DOWN"))	HistComboBox->SetFocus();
	else handled = false;

	if (handled) Key = 0;
}

//---------------------------------------------------------------------------
void __fastcall TCalculator::LineEditKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (Key==VK_RETURN) Key = 0;
}
//---------------------------------------------------------------------------
//履歴欄でのキー操作
//---------------------------------------------------------------------------
void __fastcall TCalculator::HistComboBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);

	bool handled = true;
	if (equal_ENTER(KeyStr)) {
		CalcLine(Trim(get_tkn(HistComboBox->Text, L'=')));
	}
	else if (contained_wd_i(KeysStr_CsrUp,   KeyStr) && !HistComboBox->DroppedDown) {
		LineEdit->SetFocus();
	}
	else if (contained_wd_i(KeysStr_CsrDown, KeyStr) && !HistComboBox->DroppedDown) {
		HistComboBox->DroppedDown = true;
	}
	else if (SameText(KeyStr, L"BKSP")) {
		UnicodeString lbuf = HistComboBox->Text;
		if (lbuf.Pos(L'=')) {
			lbuf = Trim(get_tkn(lbuf, L'=')) + L" ";
			HistComboBox->Text = lbuf;
			HistComboBox->SelStart = lbuf.Length();
		}
	}
	else handled = false;

	if (handled) Key = 0;
}

//---------------------------------------------------------------------------
void __fastcall TCalculator::AngleActionExecute(TObject *Sender)
{
	AngleMode = (AngleMode + 1)%3;
}
//---------------------------------------------------------------------------
void __fastcall TCalculator::AngleActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Caption = (AngleMode==1)? L"RAD" : (AngleMode==2)? L"GRAD" : L"DEG";
}

//---------------------------------------------------------------------------
//DEFINE
//---------------------------------------------------------------------------
void __fastcall TCalculator::RefDefBtnClick(TObject *Sender)
{
	ConstPopupMenu->Items->Clear();

	//定数
	TMenuItem *mp;
	for (int i=HideDefConst? DefConstCount : 0; i<ConstList->Count; i++) {
		mp = new TMenuItem(ConstPopupMenu);
		mp->Caption = ConstList->Strings[i];
		mp->OnClick = RefDefItemClick;
		ConstPopupMenu->Items->Add(mp);
	}

	//関数
	if (FuncList->Count>0) {
		mp = new TMenuItem(ConstPopupMenu);
		mp->Caption = L"-";
		ConstPopupMenu->Items->Add(mp);
		for (int i=0; i<FuncList->Count; i++) {
			mp = new TMenuItem(ConstPopupMenu);
			mp->Caption = FuncList->Strings[i];
			mp->OnClick = RefDefItemClick;
			ConstPopupMenu->Items->Add(mp);
		}
	}

	//編集
	mp = new TMenuItem(ConstPopupMenu);
	mp->Caption = L"-";
	ConstPopupMenu->Items->Add(mp);
	mp = new TMenuItem(ConstPopupMenu);
	mp->Action = EditDefAction;
	ConstPopupMenu->Items->Add(mp);

	Mouse->CursorPos = RefDefBtn->ClientToScreen(Point(8, 8));
	TPoint p = Mouse->CursorPos;
	ConstPopupMenu->Popup(p.x, p.y);
}
//---------------------------------------------------------------------------
void __fastcall TCalculator::RefDefItemClick(TObject *Sender)
{
	AppendToLine(ReplaceStr(get_tkn(((TMenuItem*)Sender)->Caption, L'='), L"&", L""));
}

//---------------------------------------------------------------------------
//定義ファイルの編集
//---------------------------------------------------------------------------
void __fastcall TCalculator::EditDefActionExecute(TObject *Sender)
{
	UnicodeString fnam = ExePath + CALC_INI_FILE;
	auto def_file = std::make_unique<UsrIniFile>(fnam);
	if (def_file->SectionList->Count==0) {
		//新規作成
		def_file->WriteString(L"Constant", L"Tax",    L"0.08\t消費税");
		def_file->WriteString(L"Function", L"cot(X)", L"1/tan(X)\t余接");
		def_file->WriteBool(L"Option", L"HideDefConst", false);
		def_file->UpdateFile(true);
	}
	open_by_TextEditor(fnam);
}

//---------------------------------------------------------------------------
//NOW
//---------------------------------------------------------------------------
void __fastcall TCalculator::NowBtnClick(TObject *Sender)
{
	AppendToLine(FormatDateTime(L"hh:nn:ss", Now()));
}

//---------------------------------------------------------------------------
//16進/10進変換
//---------------------------------------------------------------------------
void __fastcall TCalculator::ToHexDecActionExecute(TObject *Sender)
{
	try {
		bool is_h = IsHexStr(LineEdit->Text);
		SetLineEdit(LongDoubleToStr(EvalNumStr(LineEdit->Text), !is_h));
	}
	catch (...) {
		ShowError();
	}
}
//---------------------------------------------------------------------------
void __fastcall TCalculator::ToHexDecActionUpdate(TObject *Sender)
{
	UnicodeString s = LineEdit->Text;
	((TAction *)Sender)->Caption = IsHexStr(s)? L"D&EC" : L"H&EX";
	((TAction *)Sender)->Enabled = IsHexOrInt(s);
}

//---------------------------------------------------------------------------
//NOT
//---------------------------------------------------------------------------
void __fastcall TCalculator::NotActionExecute(TObject *Sender)
{
	try {
		__int64 v = StrToInt64(LineEdit->Text);
		v = ~v;
		SetLineEdit(LongDoubleToStr(v, IsHexStr(LineEdit->Text)));
	}
	catch (...) {
		ShowError();
	}
}
//---------------------------------------------------------------------------
void __fastcall TCalculator::NotActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = IsHexOrInt(LineEdit->Text);
}

//---------------------------------------------------------------------------
//AC
//---------------------------------------------------------------------------
void __fastcall TCalculator::AcBtnClick(TObject *Sender)
{
	if (HistComboBox->Focused())
		HistComboBox->Text = EmptyStr;
	else
		LineEdit->Text	   = EmptyStr;
}
//---------------------------------------------------------------------------

