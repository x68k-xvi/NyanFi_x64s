/**
 * @file usr_dxf.h
 * @brief ASCII DXF の簡易2Dプレビュー
 */
//---------------------------------------------------------------------------
#ifndef UsrDxfH
#define UsrDxfH

//---------------------------------------------------------------------------
/**
 * @brief ASCII DXF の ENTITIES セクションをビットマップへ描画する
 * @details LINE、LWPOLYLINE、POLYLINE、CIRCLE、ARC、SPLINE、TEXT、MTEXT、INSERT を対象とする。
 */
bool DXF_load_preview(UnicodeString fnam, Graphics::TBitmap *o_bmp,
	int img_type, TColor bg_color);

/** @brief DXF先頭部分からヘッダー情報を取得する。 */
void DXF_get_info(UnicodeString fnam, TStringList *lst);

#endif
