/**
 * @file CvEncDlg.h
 * @brief 文字コードの変換ダイアログ
 */
//---------------------------------------------------------------------------
#ifndef CvEncDlgH
#define CvEncDlgH

//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <Vcl.Controls.hpp>
#include <Vcl.StdCtrls.hpp>
#include <Vcl.Forms.hpp>

//---------------------------------------------------------------------------
/**
 * @brief 文字コードの変換ダイアログ
 */
class TCvTxtEncDlg : public TForm
{
__published:	// IDE で管理されるコンポーネント
	TButton *CanButton;
	TButton *OkButton;
	TCheckBox *BomCheckBox;
	TCheckBox *CurrentCheckBox;
	TLabel *DestLabel;
	TComboBox *OutCodeComboBox;
	TComboBox *OutLnBrkComboBox;
	TLabel *Label1;
	TLabel *Label2;

	void __fastcall FormCreate(TObject *Sender);
	void __fastcall FormShow(TObject *Sender);
	void __fastcall FormClose(TObject *Sender, TCloseAction &Action);
	void __fastcall FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift);
	void __fastcall OutCodeComboBoxClick(TObject *Sender);
	void __fastcall CurrentCheckBoxClick(TObject *Sender);

private:	// ユーザー宣言

public:		// ユーザー宣言
	UnicodeString TitleInf;
	UnicodeString OppPath;
	bool OppPathAvailable;

	__fastcall TCvTxtEncDlg(TComponent* Owner);
};
//---------------------------------------------------------------------------
extern PACKAGE TCvTxtEncDlg *CvTxtEncDlg;
//---------------------------------------------------------------------------
#endif
