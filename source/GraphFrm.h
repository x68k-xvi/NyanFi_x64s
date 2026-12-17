/**
 * @file GraphFrm.h
 * @brief グラフ表示
 */
//---------------------------------------------------------------------------
#ifndef GraphFrmH
#define GraphFrmH

//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <System.Actions.hpp>
#include <Vcl.Controls.hpp>
#include <Vcl.StdCtrls.hpp>
#include <Vcl.Forms.hpp>
#include <Vcl.ExtCtrls.hpp>
#include <Vcl.ActnList.hpp>
#include <Vcl.Menus.hpp>
#include <memory>
#include <vector>
#include "csv_graph_scale.h"

//---------------------------------------------------------------------------
/**
 * @brief グラフ表示
 */
class TGraphForm : public TForm
{
__published:	// IDE で管理されるコンポーネント
	TAction *ShowAveAction;
	TAction *ShowMaxAction;
	TAction *ShowMinAction;
	TAction *IncludeZeroAction;
	TActionList *ActionList1;
	TButton *HiddenCanBtn;
	TMenuItem *CopyImgItem;
	TMenuItem *Sep_1;
	TMenuItem *ShowAveItem;
	TMenuItem *ShowMaxItem;
	TMenuItem *ShowMinItem;
	TMenuItem *IncludeZeroItem;
	TPaintBox *PaintBox1;
	TPopupMenu *PopupMenu1;

	void __fastcall FormCreate(TObject *Sender);
	void __fastcall FormShow(TObject *Sender);
	void __fastcall FormClose(TObject *Sender, TCloseAction &Action);
	void __fastcall FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift);
	void __fastcall PaintBox1Paint(TObject *Sender);
	void __fastcall PaintBox1MouseDown(TObject *Sender, TMouseButton Button, TShiftState Shift, int X, int Y);
	void __fastcall PaintBox1MouseMove(TObject *Sender, TShiftState Shift, int X, int Y);
	void __fastcall PaintBox1MouseLeave(TObject *Sender);
	void __fastcall CopyImgItemClick(TObject *Sender);
	void __fastcall ShowInfActionExecute(TObject *Sender);

private:	// ユーザー宣言
	long double MinItemValue;
	long double MaxItemValue;
	long double AveItemValue;
	int FirstRow, LastRow;
	int HoverIndex, SelectedIndex;
	TRect PlotRect;
	CsvGraphScale::Axis ValueAxis;
	UnicodeString RangeText, CountText;
	std::vector<CsvGraphScale::Point> Values;

	void __fastcall ClearValues();
	void __fastcall DrawGraph(TCanvas *canvas, int width, int height);
	int __fastcall PointX(int row);
	int __fastcall PointY(long double value);
	int __fastcall NearestAt(int x, int y);

public:		// ユーザー宣言
	TStringList *DataList;
	int  CsvCol;
	bool TopIsHeader;

	__fastcall TGraphForm(TComponent* Owner);
};
//---------------------------------------------------------------------------
extern PACKAGE TGraphForm *GraphForm;
//---------------------------------------------------------------------------
#endif
