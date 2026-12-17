// CSV集計の数値判定と統計処理。VCL に依存させず、回帰テストでも使用する。
#ifndef CsvCalcStatsH
#define CsvCalcStatsH

#include <algorithm>
#include <cmath>
#include <cwctype>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

namespace CsvCalcStats {

inline bool Digit(wchar_t c) { return c>=L'0' && c<=L'9'; }

// 項目全体を判定する。小数点は .、桁区切りは整数部の3桁ごとの ,。
inline bool ParseNumber(const std::wstring &text, long double &value)
{
	std::size_t begin = 0, end = text.size();
	while (begin<end && std::iswspace(text[begin])) ++begin;
	while (end>begin && std::iswspace(text[end-1])) --end;
	if (begin==end) return false;
	std::wstring s = text.substr(begin, end-begin);
	std::size_t p = 0;
	if (s[p]==L'+' || s[p]==L'-') ++p;
	std::size_t first = p;
	while (p<s.size() && Digit(s[p])) ++p;
	std::size_t integer_digits = p-first;
	if (p<s.size() && s[p]==L',') {
		if (integer_digits==0 || integer_digits>3) return false;
		while (p<s.size() && s[p]==L',') {
			first = ++p;
			while (p<s.size() && Digit(s[p])) ++p;
			if (p-first!=3) return false;
		}
	}
	std::size_t fraction_digits = 0;
	if (p<s.size() && s[p]==L'.') {
		first = ++p;
		while (p<s.size() && Digit(s[p])) ++p;
		fraction_digits = p-first;
	}
	if (integer_digits==0 && fraction_digits==0) return false;
	if (p<s.size() && (s[p]==L'e' || s[p]==L'E')) {
		++p;
		if (p<s.size() && (s[p]==L'+' || s[p]==L'-')) ++p;
		first = p;
		while (p<s.size() && Digit(s[p])) ++p;
		if (p==first) return false;
	}
	if (p!=s.size()) return false;
	s.erase(std::remove(s.begin(), s.end(), L','), s.end());
	std::wistringstream input(s);
	input.imbue(std::locale::classic());
	long double result = 0;
	input >> result;
	if (input.fail() || !std::isfinite(result)) return false;
	// 非ゼロの仮数が変換時にゼロへアンダーフローした場合も除外する。
	if (result==0) {
		for (wchar_t c : s) {
			if (c==L'e' || c==L'E') break;
			if (c>=L'1' && c<=L'9') return false;
		}
	}
	value = result;
	return true;
}

inline std::wstring FormatNumber(long double value,
	int precision = std::numeric_limits<long double>::digits10)
{
	if (!std::isfinite(value)) return L"計算範囲外";
	if (value==0) return L"0";
	std::wostringstream output;
	output.imbue(std::locale::classic());
	output << std::setprecision(precision) << value;
	return output.str();
}

// 境界は通常6桁で表示する。隣り合う境界が同じ表示になる場合だけ
// 全境界の有効桁数を増やし、区間を見分けられるようにする。
inline std::vector<std::wstring> FormatBoundaries(const std::vector<long double> &edges)
{
	std::vector<std::wstring> labels;
	for (int precision=6; precision<=std::numeric_limits<long double>::max_digits10; ++precision) {
		labels.clear();
		bool distinct = true;
		for (long double edge : edges) {
			std::wstring label = FormatNumber(edge, precision);
			if (!labels.empty() && labels.back()==label) distinct = false;
			labels.push_back(label);
		}
		if (distinct) break;
	}
	return labels;
}

// 昇順の値について、位置 (n-1)*p の両隣を線形補間する (Type 7)。
inline long double Quantile(const std::vector<long double> &values, long double p)
{
	long double position = (values.size()-1)*p;
	std::size_t index = static_cast<std::size_t>(position);
	long double fraction = position-index;
	if (fraction==0 || index+1==values.size()) return values[index];
	return values[index]*(1-fraction) + values[index+1]*fraction;
}

struct Summary {
	long double total = 0, mean = 0, variance = 0, standard_deviation = 0;
	long double minimum = 0, maximum = 0, median = 0, q1 = 0, q3 = 0;
	std::vector<long double> edges;
	std::vector<int> frequencies;
};

// 空の入力では空の度数分布を返す。呼び出し側で件数内訳を表示する。
inline Summary Calculate(std::vector<long double> &values)
{
	Summary result;
	if (values.empty()) return result;
	std::sort(values.begin(), values.end());
	result.minimum = values.front();
	result.maximum = values.back();
	result.median = Quantile(values, 0.5L);
	result.q1 = Quantile(values, 0.25L);
	result.q3 = Quantile(values, 0.75L);
	// 補償付き加算で合計と平均の丸め誤差を抑える。
	long double correction = 0, mean_correction = 0;
	for (long double v : values) {
		long double y = v-correction, next = result.total+y;
		correction = (next-result.total)-y;
		result.total = next;
		y = v/values.size()-mean_correction;
		next = result.mean+y;
		mean_correction = (next-result.mean)-y;
		result.mean = next;
	}
	if (result.minimum==result.maximum) result.mean = result.minimum;
	// 最大偏差で正規化してから二乗し、中間計算のオーバーフローを抑える。
	long double scale = 0;
	for (long double v : values) scale = (std::max)(scale, std::fabs(v-result.mean));
	if (scale>0) {
		long double squares = 0;
		for (long double v : values) {
			long double delta = (v-result.mean)/scale;
			squares += delta*delta;
		}
		result.standard_deviation = std::sqrt(squares/values.size())*scale;
		result.variance = result.standard_deviation*result.standard_deviation;
	}
	int classes = 1 + static_cast<int>(std::log2(static_cast<long double>(values.size()))+0.5L);
	result.edges.push_back(result.minimum);
	if (result.minimum!=result.maximum) {
		for (int i=1; i<classes; ++i) {
			long double f = static_cast<long double>(i)/classes;
			long double edge = result.minimum*(1-f)+result.maximum*f;
			// 表現可能な境界が重なる場合は、幅ゼロの区間を作らない。
			if (edge>result.edges.back() && edge<result.maximum) result.edges.push_back(edge);
		}
		result.edges.push_back(result.maximum);
	}
	result.frequencies.assign((std::max)(std::size_t(1), result.edges.size()-1), 0);
	for (long double v : values) {
		std::size_t index = std::upper_bound(result.edges.begin(), result.edges.end(), v)-result.edges.begin()-1;
		index = (std::min)(index, result.frequencies.size()-1);
		++result.frequencies[index];
	}
	return result;
}
}
#endif
