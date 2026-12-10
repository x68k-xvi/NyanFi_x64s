/**
 * @file htmconv.h
 * @brief HTML→テキスト変換処理
 */
//---------------------------------------------------------------------------
#ifndef htmconvH
#define htmconvH

//---------------------------------------------------------------------------
#include <memory>
#include <vector>
#include <utility>

//---------------------------------------------------------------------------
#define DEF_LINE_WIDTH		80
#define DEF_BLANK_LN_LIMIT	3				//!< 連続空行制限

//---------------------------------------------------------------------------
#define NO_CRSPC_PTN	L"^(#{1,6}|\\s*[\\*\\+\\-]|\\s*\\d+\\.)\\s.+|^```"

//---------------------------------------------------------------------------
/**
 * @brief HTML→テキスト変換処理
 */
class HtmConv
{
private:
	UnicodeString TxtLineBuf;
	UnicodeString LinkUrl;
	bool LinkSegment = false, LinkUsed = false;
	void OpenLinkSegment();
	void CloseLinkSegment();
	bool Skip;
	bool PendingSpace;
	struct ListItem {
		bool Active = false;
		bool FirstLine = true;
		std::size_t TableDepth = 0;
		UnicodeString Prefix, Continuation;
	};
	std::vector<ListItem> ListItems;
	struct BlockContext {
		bool Quote;
		std::size_t Item, TableDepth;
	};
	std::vector<BlockContext> BlockContexts;
	UnicodeString ContainerPrefix(bool continuation = false);
	void RemoveBlockContext(bool quote, std::size_t item = 0);
	void AddBlankLine();
	void AppendPreText(const UnicodeString &text, bool &first);
	struct CellLine {
		UnicodeString Text;
		NativeInt Kind;
	};
	using TableCell = std::vector<CellLine>;
	struct TableBuffer {
		std::unique_ptr<TStringList> CellLines, ExtraLines;
		std::vector<std::vector<TableCell>> Rows;
		std::vector<TableCell> Cells;
		UnicodeString ParentText;
		bool ParentSpace;
		bool CellOpen = false, RowOpen = false;
		std::vector<int> Occupied;
		std::vector<bool> Used;
		std::size_t NextColumn = 0, CellColumn = 0;
		int ColSpan = 1, RowSpan = 1;
		TableBuffer() : CellLines(std::make_unique<TStringList>()), ExtraLines(std::make_unique<TStringList>()) {}
	};
	std::vector<std::unique_ptr<TableBuffer>> Tables;
	TStringList *Output();
	void BeginCell(const UnicodeString &token, const UnicodeString &tag);
	void BeginRow();
	void FinishCell();
	void FinishRowGroup();
	void FinishRow();
	void BeginTable();
	void EndTable();
	int InlineStart;	//まだ本文がないMarkdown開始記号の位置
	struct RuleLine {
		int Index;
		bool Header;
		UnicodeString Prefix;
	};
	std::vector<RuleLine> RuleLines;
	bool TableRules = false;	//表内の罫線は列幅・行内容にも影響する
	bool fPRE, fXMP;
	int CodeFenceLine;
	UnicodeString CodeFencePrefix, CodeFenceOpeningPrefix;
	void BeginCodeBlock();
	void EndCodeBlock();
	int  BQ_level;
	std::unique_ptr<TStringList> HtmBufOwner;
	std::unique_ptr<TStringList> TxtBufOwner;

	UnicodeString int_to_alpha(int n);
	UnicodeString int_to_roman(int n);
	void Tokenize(TStringList *tokens);
	void RemoveEmptyEmphasis(TStringList *tokens);
	void AppendText(const UnicodeString &text);
	UnicodeString EscapeMarkdown(const UnicodeString &text);
	UnicodeString MarkdownUrl(const UnicodeString &url);
	void AppendPendingSpace();
	void AppendInlineOpen(const UnicodeString &mark);

	UnicodeString ToAbsUrl(UnicodeString url);
	UnicodeString GetTag(UnicodeString s);
	void FlushText(UnicodeString s = EmptyStr, bool force_line = false);
	void AddHR();

	bool is_rel_url(const UnicodeString &s);

	void DecLevel(int &n)
	{
		n = std::max(n - 1, 0);
	}

public:
	HtmConv();
	~HtmConv();

	UnicodeString FileName;		//!< ファイル名
	UnicodeString UrlStr;		//!< URL
	UnicodeString TopLevel;		//!< トップレベル
	UnicodeString Scheme;		//!< スキーム
	UnicodeString BaseUrl;

	TStringList *HtmBuf;		//!< HTML文書入力バッファ (所有権は HtmBufOwner)
	TStringList *TxtBuf;		//!< テキスト出力バッファ (所有権は TxtBufOwner)

	int  CodePage;				//!< 出力コードページ

	bool ToMarkdown;			//!< Markdown に変換

	int  LineWidth;				//!< 桁数
	UnicodeString HeaderStr;	//!< 見出し文字(;区切り)
	UnicodeString UlMarkStr;	//!< ULマーク
	UnicodeString InsHrClass;	//!< 指定クラスのDIVの前に罫線挿入

	bool InsHdrInf;				//!< ヘッダ情報を挿入
	bool InsHrSection;			//!< <section>の前に罫線挿入
	bool InsHrArticle;			//!< <article>の前に罫線挿入
	bool InsHrNav;				//!< <nav>の前に罫線挿入

	UnicodeString DelBlkCls;	//!< 削除部分の class リスト
	UnicodeString DelBlkId;		//!< 削除部分の id リスト

	UnicodeString Title;
	UnicodeString Description;
	UnicodeString Keywords;

	/**
	 * @brief 指定属性のブロックを削除
	 * @param[in,out] lst バッファ 
	 * @param anam 属性名
	 * @param aval 属性値
	 */
	void DelAtrBlock(TStringList *lst, UnicodeString anam, UnicodeString aval);

	/**
	 * @brief 要素から指定した属性の値を取得
	 * @param s 対象文字列
	 * @param t タグ名
	 * @param a 属性名
	 * @param present 属性の有無を取得する場合の出力先(boolean属性にも対応)
	 * @return UnicodeString 
	 */
	UnicodeString GetTagAtr(UnicodeString s, UnicodeString t, const _TCHAR *a, bool *present = nullptr);

	/** @brief 実体参照の解決 */
	UnicodeString RefEntity(UnicodeString s);

	/** @brief 表示幅を更新する。表内に罫線がある場合は列幅も含めて再変換する */
	void SetLineWidth(int width);

	/** @brief 変換処理 */
	void Convert();
};
//---------------------------------------------------------------------------
#endif
