// ビットマップビュー
#include "UserFunc.h"
#include "Global.h"
#include "TxtViewer.h"
#include "BitmapFrm.h"
#include "bitmap_view_data.h"
#include <Vcl.Clipbrd.hpp>
#pragma package(smart_init)
#pragma resource "*.dfm"
TBitmapForm *BitmapForm;

namespace {
bool ViewerAvailable()
{
 return !UnInitializing && TxtViewer && TxtViewer->isBinary && TxtViewer->MMF.get();
}
BitmapViewData::Size DataSize()
{
 if (!ViewerAvailable() || TxtViewer->TopAddress<0) return 0;
 auto r=BitmapViewData::Loaded(TxtViewer->TopAddress, TxtViewer->BinarySize, TxtViewer->BinFileSize);
 return r.end-r.begin;
}
void FocusMainForm()
{
 if (Application && Application->MainForm && Application->MainForm->CanFocus())
  Application->MainForm->SetFocus();
}
TRGBTriple ToRGBTriple(TColor color)
{
 int rgb=ColorToRGB(color);
 TRGBTriple r; r.rgbtRed=GetRValue(rgb); r.rgbtGreen=GetGValue(rgb); r.rgbtBlue=GetBValue(rgb); return r;
}
}
__fastcall TBitmapForm::TBitmapForm(TComponent* Owner): TForm(Owner) {}
void __fastcall TBitmapForm::FormCreate(TObject *Sender)
{
 MapWidth=128; ZoomFactor=1; CursorOffset=-1; ContextAddress=-1; ContextValue=-1;
 for (int i=0;i<256;++i) {
  auto kind=BitmapViewData::Classify(i);
  BitPalette[i]=ToRGBTriple(kind==BitmapViewData::ByteClass::Null? clBlack :
   kind==BitmapViewData::ByteClass::Control? clFuchsia :
   kind==BitmapViewData::ByteClass::Printable? clYellow : clBlue);
 }
 ZoomRoot=new TMenuItem(this); ZoomRoot->Caption=L"拡大率"; PopupMenu1->Items->Add(ZoomRoot);
 for (int z=1;z<=8;z*=2) {
  auto item=new TMenuItem(this); item->Caption=IntToStr(z)+L"倍"; item->Tag=z;
  item->RadioItem=true; item->OnClick=ZoomItemClick; ZoomRoot->Add(item);
 }
 for (auto menu : {PopupMenu1,PopupMenu2}) {
  auto sep=new TMenuItem(this); sep->Caption=L"-"; menu->Items->Add(sep);
  const wchar_t *labels[]={L"アドレスをコピー (16進)",L"アドレスをコピー (10進)",L"値をコピー (16進)",L"値をコピー (10進)"};
  for (int i=0;i<(menu==PopupMenu1?4:2);++i) {
   auto item=new TMenuItem(this); item->Caption=labels[i]; item->Tag=i; item->OnClick=CopyItemClick;
   menu->Items->Add(item); CopyItems.push_back(item);
  }
  auto legend=new TMenuItem(this); legend->Caption=L"色の凡例・操作方法"; legend->OnClick=LegendItemClick;
  menu->Items->Add(legend); menu->OnPopup=PopupMenuPopup;
 }
 FileMapBox->Hint=L"緑: 読み込み済み範囲 / 赤枠: 表示範囲\nクリックで移動";
}
void __fastcall TBitmapForm::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
 IniFile->LoadPosInfo(this, DialogCenter); SetToolWinBorder(this);
 ZoomFactor=IniFile->ReadIntGen(L"BitmapFormZoom",1);
 if (!BitmapViewData::ValidZoom(ZoomFactor)) ZoomFactor=1;
 MapWidth=IniFile->ReadIntGen(L"BitmapFormMapWidth",128);
 if (MapWidth!=128 && MapWidth!=256) MapWidth=128;
 Constraints->MaxWidth=0;
 set_BtnMarkStyle(TopButton,UBMK_VTOP); set_BtnMarkStyle(PreButton,UBMK_VUP);
 set_BtnMarkStyle(NxtButton,UBMK_VDOWN); set_BtnMarkStyle(EndButton,UBMK_VEND);
 BorderPanel->Color=TStyleManager::ActiveStyle->GetSystemColor(clAppWorkSpace);
 MapScrBox->Color=BorderPanel->Color;
 setup_Panel(SttPanel,SttBarFont);
 SttPanel->Color=TStyleManager::ActiveStyle->GetSystemColor(clBtnFace);
 SttPanel->Font->Color=TStyleManager::ActiveStyle->GetSystemColor(clBtnText);
 RefreshData();
}
void __fastcall TBitmapForm::FormHide(TObject *Sender)
{
 IniFile->SavePosInfo(this); IniFile->WriteIntGen(L"BitmapFormMapWidth",MapWidth);
 IniFile->WriteIntGen(L"BitmapFormZoom",ZoomFactor);
}
void __fastcall TBitmapForm::FormKeyDown(TObject *Sender, WORD &Key,TShiftState Shift)
{
 int p=MapScrBox->VertScrollBar->Position;
 switch (Key) {
 case VK_ESCAPE: Close(); break;
 case VK_F6: FocusMainForm(); break;
 case VK_UP: p-=ZoomFactor; break;
 case VK_DOWN: p+=ZoomFactor; break;
 case VK_PRIOR: p-=MapScrBox->ClientHeight; break;
 case VK_NEXT: p+=MapScrBox->ClientHeight; break;
 case VK_HOME: p=0; break;
 case VK_END: p=MapScrBox->VertScrollBar->Range; break;
 case VK_LEFT: MapScrBox->HorzScrollBar->Position-=ZoomFactor; Key=0; return;
 case VK_RIGHT: MapScrBox->HorzScrollBar->Position+=ZoomFactor; Key=0; return;
 default: return;
 }
 if (Key!=VK_ESCAPE && Key!=VK_F6) MapScrBox->VertScrollBar->Position=(std::max)(0,p);
 FileMapBox->Invalidate(); Key=0;
}
void __fastcall TBitmapForm::FormMouseWheel(TObject *Sender,TShiftState Shift,int WheelDelta,TPoint &MousePos,bool &Handled)
{
 if (Shift.Contains(ssCtrl)) {
  int z=WheelDelta>0? ZoomFactor*2:ZoomFactor/2;
  if (BitmapViewData::ValidZoom(z)) SetView(MapWidth,z);
 } else MapScrBox->VertScrollBar->Position=(std::max)(0,MapScrBox->VertScrollBar->Position-WheelDelta/120*3*ZoomFactor);
 FileMapBox->Invalidate(); Handled=true;
}
void __fastcall TBitmapForm::RefreshData()
{
 ContextAddress=-1; ContextValue=-1;
 MapScrBox->HorzScrollBar->Position=0; MapScrBox->VertScrollBar->Position=0;
 BitmapBox->SetBounds(0,0,MapWidth*ZoomFactor,
  static_cast<int>((std::max)(BitmapViewData::Size(1),BitmapViewData::Rows(DataSize(),MapWidth)*ZoomFactor)));
 UpdateCursor(); FileMapBox->Invalidate();
}
void __fastcall TBitmapForm::UpdateCursor()
{
 CursorOffset=DataSize()? static_cast<__int64>(TxtViewer->get_CurAddrR()): -1;
 ShowByte(CursorOffset); BitmapBox->Invalidate();
}
void __fastcall TBitmapForm::BitmapBoxPaint(TObject *Sender)
{
 auto cv=BitmapBox->Canvas;
 cv->Brush->Color=MapScrBox->Color; cv->FillRect(cv->ClipRect);
 if (!DataSize()) { ShowByte(-1); return; }
 if (MapScrBox->ClientHeight<=0) return;
 try {
  int row=MapScrBox->VertScrollBar->Position/ZoomFactor;
  int rows=MapScrBox->ClientHeight/ZoomFactor+2;
  if (!RenderBitmap) RenderBitmap=std::make_unique<Graphics::TBitmap>();
  RenderBitmap->PixelFormat=pf24bit; RenderBitmap->SetSize(MapWidth,rows);
  auto adr=static_cast<BitmapViewData::Size>(row)*MapWidth;
  auto size=DataSize(); auto bg=ToRGBTriple(MapScrBox->Color);
  for (int y=0;y<rows;++y) {
   auto pixels=reinterpret_cast<TRGBTriple *>(RenderBitmap->ScanLine[y]);
   for (int x=0;x<MapWidth;++x,++adr) pixels[x]=adr<size?BitPalette[TxtViewer->MMF->Bytes[static_cast<unsigned>(adr)]]:bg;
  }
  SetStretchBltMode(cv->Handle,COLORONCOLOR);
  StretchBlt(cv->Handle,0,row*ZoomFactor,MapWidth*ZoomFactor,rows*ZoomFactor,
   RenderBitmap->Canvas->Handle,0,0,MapWidth,rows,SRCCOPY);
  if (CursorOffset>=0 && static_cast<BitmapViewData::Size>(CursorOffset)<size) {
   int x=CursorOffset%MapWidth*ZoomFactor, y=CursorOffset/MapWidth*ZoomFactor;
   cv->Brush->Color=clBlack; cv->FrameRect(TRect(x-2,y-2,x+ZoomFactor+2,y+ZoomFactor+2));
   cv->Brush->Color=clWhite; cv->FrameRect(TRect(x-1,y-1,x+ZoomFactor+1,y+ZoomFactor+1));
  }
  FileMapBox->Invalidate();
 } catch (...) { SttPanel->Caption=L" 描画できません"; SttPanel->Hint=L"ビットマップの描画に失敗しました。拡大率やウィンドウサイズを小さくして再試行してください。"; }
}
void __fastcall TBitmapForm::ShowByte(__int64 offset)
{
 if (offset<0 || static_cast<BitmapViewData::Size>(offset)>=DataSize()) {
  SttPanel->Caption=DataSize()?EmptyStr:UnicodeString(L" データなし"); SttPanel->Hint=EmptyStr; return;
 }
 auto adr=TxtViewer->TopAddress+offset; int value=TxtViewer->MMF->Bytes[static_cast<unsigned>(offset)];
 SttPanel->Caption=L" "+get_AddrStr(adr)+L" : "+IntToHex(value,2);
 SttPanel->Hint=L"アドレス: "+IntToHex(adr,8)+L" ("+IntToStr(adr)+L")\n値: 0x"+IntToHex(value,2)+L" ("+IntToStr(value)+L")";
 BitmapBox->Hint=SttPanel->Hint;
}
void __fastcall TBitmapForm::BitmapBoxMouseMove(TObject *Sender,TShiftState Shift,int X,int Y)
{ ShowByte(BitmapViewData::Offset(X,Y,MapWidth,ZoomFactor,DataSize())); }
void __fastcall TBitmapForm::MouseLeave(TObject *Sender) { ShowByte(CursorOffset); }
void __fastcall TBitmapForm::ViewResize(TObject *Sender)
{ if (FileMapBox) FileMapBox->Invalidate(); if (BitmapBox) BitmapBox->Invalidate(); }
void __fastcall TBitmapForm::BitmapBoxMouseDown(TObject *Sender,TMouseButton Button,TShiftState Shift,int X,int Y)
{
 auto off=BitmapViewData::Offset(X,Y,MapWidth,ZoomFactor,DataSize());
 if (Button==mbLeft && off>=0) { TxtViewer->ToAddrR(static_cast<unsigned>(off)); if(MapScrBox->CanFocus()) MapScrBox->SetFocus(); }
}
void __fastcall TBitmapForm::FileMapBoxPaint(TObject *Sender)
{
 auto cv=FileMapBox->Canvas; auto rc=FileMapBox->ClientRect;
 cv->Brush->Color=col_bgPrgBar; cv->FillRect(rc);
 if (!DataSize()) return;
 auto loaded=BitmapViewData::Loaded(TxtViewer->TopAddress,DataSize(),TxtViewer->BinFileSize);
 auto p=BitmapViewData::ToPixels(loaded,TxtViewer->BinFileSize,FileMapBox->Height);
 cv->Brush->Color=clLime; cv->FillRect(TRect(0,p.begin,FileMapBox->Width,p.end));
 auto r=BitmapViewData::Visible(DataSize(),MapWidth,ZoomFactor,MapScrBox->HorzScrollBar->Position,
  MapScrBox->VertScrollBar->Position,MapScrBox->ClientWidth,MapScrBox->ClientHeight);
 p=BitmapViewData::ToPixels({loaded.begin+r.begin,loaded.begin+r.end},TxtViewer->BinFileSize,FileMapBox->Height);
 cv->Brush->Color=clRed; cv->FrameRect(TRect(0,p.begin,FileMapBox->Width,p.end));
}
__int64 __fastcall TBitmapForm::GetMapAddr(int X,int Y)
{ return ViewerAvailable()?BitmapViewData::MapAddress(Y,FileMapBox->ClientHeight,TxtViewer->BinFileSize):-1; }
void __fastcall TBitmapForm::FileMapBoxMouseDown(TObject *Sender,TMouseButton Button,TShiftState Shift,int X,int Y)
{
 auto adr=GetMapAddr(X,Y);
 if (Button==mbLeft && adr>=0) { TxtViewer->AssignBin(adr,true); TxtViewer->ToAddrR(0); }
}
void __fastcall TBitmapForm::FileMapBoxMouseMove(TObject *Sender,TShiftState Shift,int X,int Y)
{
 auto adr=GetMapAddr(X,Y); SttPanel->Caption=adr>=0?L" "+get_AddrStr(adr):EmptyStr;
 SttPanel->Hint=adr>=0?L"アドレス: "+IntToStr(adr):EmptyStr;
}
void __fastcall TBitmapForm::SetView(int width,int zoom)
{
 auto address=static_cast<BitmapViewData::Size>(MapScrBox->VertScrollBar->Position/ZoomFactor)*MapWidth+
  MapScrBox->HorzScrollBar->Position/ZoomFactor;
 MapWidth=width; ZoomFactor=zoom;
 BitmapBox->Width=MapWidth*ZoomFactor;
 BitmapBox->Height=static_cast<int>((std::max)(BitmapViewData::Size(1),BitmapViewData::Rows(DataSize(),MapWidth)*ZoomFactor));
 MapScrBox->VertScrollBar->Position=static_cast<int>(address/MapWidth)*ZoomFactor;
 MapScrBox->HorzScrollBar->Position=static_cast<int>(address%MapWidth)*ZoomFactor;
 BitmapBox->Invalidate(); FileMapBox->Invalidate();
}
void __fastcall TBitmapForm::SetMapWidth(int w) { SetView(w==256?256:128,ZoomFactor); }
void __fastcall TBitmapForm::MapWidthActionExecute(TObject *Sender)
{ auto a=dynamic_cast<TAction *>(Sender); if(a) SetMapWidth(a->Tag); }
void __fastcall TBitmapForm::MapWidthActionUpdate(TObject *Sender)
{ auto a=dynamic_cast<TAction *>(Sender); if(a) a->Checked=a->Tag==MapWidth; }
void __fastcall TBitmapForm::ZoomItemClick(TObject *Sender)
{ auto item=dynamic_cast<TMenuItem *>(Sender); if(item) SetView(MapWidth,item->Tag); }
void __fastcall TBitmapForm::PopupMenuPopup(TObject *Sender)
{
 ContextAddress=-1; ContextValue=-1;
 TPoint point; GetCursorPos(&point);
 if (Sender==PopupMenu2) { point=FileMapBox->ScreenToClient(point); ContextAddress=GetMapAddr(point.x,point.y); }
 else {
  point=BitmapBox->ScreenToClient(point);
  auto off=BitmapViewData::Offset(point.x,point.y,MapWidth,ZoomFactor,DataSize());
  // キーボードから開いた場合は現在のバイナリカーソルを対象にする。
  if (GetKeyState(VK_APPS)<0 || GetKeyState(VK_F10)<0) off=CursorOffset;
  if (off>=0 && static_cast<BitmapViewData::Size>(off)<DataSize()) {
   ContextAddress=TxtViewer->TopAddress+off; ContextValue=TxtViewer->MMF->Bytes[static_cast<unsigned>(off)];
  }
 }
 for (auto item:CopyItems) item->Enabled=item->Tag<2?ContextAddress>=0:ContextValue>=0;
 for (int i=0;i<ZoomRoot->Count;++i) ZoomRoot->Items[i]->Checked=ZoomRoot->Items[i]->Tag==ZoomFactor;
}
void __fastcall TBitmapForm::CopyItemClick(TObject *Sender)
{
 auto item=dynamic_cast<TMenuItem *>(Sender); if(!item) return;
 if (item->Tag<2 && ContextAddress>=0) Clipboard()->AsText=item->Tag==0?IntToHex(ContextAddress,8):IntToStr(ContextAddress);
 else if (item->Tag>=2 && ContextValue>=0) Clipboard()->AsText=item->Tag==2?IntToHex(ContextValue,2):IntToStr(ContextValue);
}
void __fastcall TBitmapForm::LegendItemClick(TObject *Sender)
{
 Application->MessageBox(L"黒: 00\n赤紫: 01～1F・7F (制御文字)\n黄: 20～7E (ASCII表示文字)\n青: 80～FF\n\n左の全体マップ: 緑は読み込み済み範囲、赤枠は表示範囲\n白黒の枠: バイナリカーソル\n\n矢印・PageUp/Down・Home/End: スクロール\nCtrl+ホイール: 拡大率変更\nF6: ビューアへ戻る / Esc: 閉じる",L"ビットマップビュー",MB_OK);
}
void __fastcall TBitmapForm::SetTopAdrActionExecute(TObject *Sender)
{
	if (ViewerAvailable()) TxtViewer->TextTop();
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetTopAdrActionUpdate(TObject *Sender)
{
	TAction *action = dynamic_cast<TAction *>(Sender);
	if (action) action->Enabled = ViewerAvailable() && (TxtViewer->TopAddress!=0);
}
//---------------------------------------------------------------------------
//先頭アドレスをファイルの先行部に
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetPreAdrActionExecute(TObject *Sender)
{
	if (!ViewerAvailable()) return;

	__int64 adr = TxtViewer->TopAddress - ViewBinLimitSize;
	if (adr<0) adr = 0;
	TxtViewer->AssignBin(adr, true);
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetPreAdrActionUpdate(TObject *Sender)
{
	TAction *action = dynamic_cast<TAction *>(Sender);
	if (action) action->Enabled = ViewerAvailable() && (TxtViewer->TopAddress!=0);
}
//---------------------------------------------------------------------------
//先頭アドレスをファイルの後続部に
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetNextAdrActionExecute(TObject *Sender)
{
	if (ViewerAvailable())
		TxtViewer->AssignBin(TxtViewer->TopAddress + TxtViewer->BinarySize, true);
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetNextAdrActionUpdate(TObject *Sender)
{
	TAction *action = dynamic_cast<TAction *>(Sender);
	if (action) action->Enabled = ViewerAvailable() && TxtViewer->isContinue;
}
//---------------------------------------------------------------------------
//終端アドレスをファイルの最後に
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetEndAdrActionExecute(TObject *Sender)
{
	if (ViewerAvailable()) TxtViewer->TextEnd();
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetEndAdrActionUpdate(TObject *Sender)
{
	TAction *action = dynamic_cast<TAction *>(Sender);
	if (action) action->Enabled = ViewerAvailable() && TxtViewer->isContinue;
}
//---------------------------------------------------------------------------
