// インスペクタの数値解釈・表示。VCL に依存しない。
#ifndef InspectorValuesH
#define InspectorValuesH
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>

namespace InspectorValues {
inline std::uint64_t ReadUnsigned(const unsigned char *bytes, unsigned count, bool big_endian)
{
	std::uint64_t result = 0;
	for (unsigned i=0; i<count; ++i)
		result = (result<<8) | bytes[big_endian? i : count-1-i];
	return result;
}
inline std::wstring GroupDigits(std::wstring text)
{
	const std::size_t first = !text.empty() && text[0]==L'-'? 1 : 0;
	for (std::size_t position=text.size(); position>first+3;) {
		position -= 3;
		text.insert(position, 1, L',');
	}
	return text;
}
inline std::wstring Integer(std::uint64_t value, unsigned bits, bool unsigned_value)
{
	const std::uint64_t mask = bits==64? (std::numeric_limits<std::uint64_t>::max)() :
		(std::uint64_t(1)<<bits)-1;
	value &= mask;
	if (!unsigned_value && (value & (std::uint64_t(1)<<(bits-1))))
		return GroupDigits(L"-"+std::to_wstring((std::uint64_t(0)-value)&mask));
	return GroupDigits(std::to_wstring(value));
}
inline std::wstring Hex(std::uint64_t value, unsigned count)
{
	std::wostringstream out;
	out.imbue(std::locale::classic());
	out << L"0x" << std::uppercase << std::hex << std::setfill(L'0') << std::setw(count*2) << value;
	return out.str();
}
template<typename T>
T ReadFloat(const unsigned char *bytes, bool big_endian)
{
	static_assert(sizeof(T)==4 || sizeof(T)==8, "IEEE float/double only");
	std::uint64_t bits = ReadUnsigned(bytes, sizeof(T), big_endian);
	T value;
	if constexpr (sizeof(T)==4) {
		std::uint32_t word = static_cast<std::uint32_t>(bits);
		std::memcpy(&value, &word, sizeof(T));
	}
	else std::memcpy(&value, &bits, sizeof(T));
	return value;
}
inline void MultiplyDecimal(std::wstring &digits, unsigned factor)
{
	unsigned carry = 0;
	for (std::size_t i=digits.size(); i>0; --i) {
		unsigned value = (digits[i-1]-L'0')*factor+carry;
		digits[i-1] = L'0'+value%10;
		carry = value/10;
	}
	if (carry) digits.insert(digits.begin(), L'0'+carry);
}
// RTL の %g が17桁を保持しない環境でも、IEEE値の有効桁を失わないようにする。
// 仮数×2^指数を十進整数と小数桁数に正確に変換し、最後にだけ丸める。
template<typename T>
std::wstring Float(T value)
{
	static_assert(sizeof(T)==4 || sizeof(T)==8, "IEEE float/double only");
	if (std::isnan(value)) return L"NaN";
	if (std::isinf(value)) return std::signbit(value)? L"-INF" : L"+INF";
	if (value==0) return std::signbit(value)? L"-0" : L"0";
	std::uint64_t bits = 0;
	if constexpr (sizeof(T)==4) {
		std::uint32_t word;
		std::memcpy(&word, &value, 4);
		bits = word;
	}
	else std::memcpy(&bits, &value, 8);
	const unsigned fraction_bits = sizeof(T)==4? 23 : 52;
	const unsigned exponent_mask = sizeof(T)==4? 0xff : 0x7ff;
	const int bias = sizeof(T)==4? 127 : 1023;
	const int precision = sizeof(T)==4? 9 : 17;
	unsigned exponent = static_cast<unsigned>((bits>>fraction_bits)&exponent_mask);
	std::uint64_t significand = bits & ((std::uint64_t(1)<<fraction_bits)-1);
	if (exponent) significand |= std::uint64_t(1)<<fraction_bits;
	int binary_exponent = (exponent? static_cast<int>(exponent)-bias : 1-bias)-static_cast<int>(fraction_bits);
	std::wstring digits = std::to_wstring(significand);
	int scale = 0;
	if (binary_exponent>=0) {
		for (int i=0; i<binary_exponent; ++i) MultiplyDecimal(digits, 2);
	}
	else {
		scale = -binary_exponent;
		for (int i=0; i<scale; ++i) MultiplyDecimal(digits, 5);
	}
	int decimal_exponent = static_cast<int>(digits.size())-scale-1;
	if (digits.size()>static_cast<std::size_t>(precision)) {
		bool trailing = false;
		for (std::size_t i=precision+1; i<digits.size(); ++i) trailing |= digits[i]!=L'0';
		bool up = digits[precision]>L'5' ||
			(digits[precision]==L'5' && (trailing || (digits[precision-1]-L'0')%2));
		digits.resize(precision);
		if (up) {
			int i = precision-1;
			while (i>=0 && digits[i]==L'9') digits[i--] = L'0';
			if (i>=0) ++digits[i];
			else { digits[0] = L'1'; ++decimal_exponent; }
		}
	}
	while (digits.size()>1 && digits.back()==L'0') digits.pop_back();
	std::wstring result;
	if (decimal_exponent<-4 || decimal_exponent>=precision) {
		result = digits.substr(0, 1);
		if (digits.size()>1) result += L"."+digits.substr(1);
		result += decimal_exponent<0? L"e-" : L"e+";
		result += std::to_wstring(std::abs(decimal_exponent));
	}
	else {
		int point = decimal_exponent+1;
		if (point<=0) result = L"0."+std::wstring(-point, L'0')+digits;
		else if (point>=static_cast<int>(digits.size())) result = digits+std::wstring(point-digits.size(), L'0');
		else result = digits.substr(0, point)+L"."+digits.substr(point);
	}
	return std::signbit(value)? L"-"+result : result;
}
inline bool Synchsafe(const unsigned char *bytes, std::uint32_t &value)
{
	value = 0;
	for (unsigned i=0; i<4; ++i) {
		if (bytes[i]&0x80) return false;
		value = (value<<7) | bytes[i];
	}
	return true;
}
inline std::wstring ByteList(const unsigned char *bytes, unsigned count)
{
	std::wstring result;
	const wchar_t digits[] = L"0123456789ABCDEF";
	for (unsigned i=0; i<count; ++i) {
		if (i) result += L' ';
		result += digits[bytes[i]>>4];
		result += digits[bytes[i]&15];
	}
	return result;
}
// 通常は最初の NUL まで。可視化時は NUL を含む全範囲を一行で表示する。
inline std::wstring Text(const std::wstring &text, bool controls)
{
	std::wstring result;
	for (wchar_t c : text) {
		if (!controls) {
			if (c==0) break;
			result += c;
			continue;
		}
		switch (c) {
		case 0: result += L"\\0"; break;
		case L'\r': result += L"\\r"; break;
		case L'\n': result += L"\\n"; break;
		case L'\t': result += L"\\t"; break;
		case L'\\': result += L"\\\\"; break;
		default:
			if (c<0x20 || c==0x7f) {
				std::wstring hex = Hex(static_cast<unsigned>(c), 1);
				result += L"\\x"+hex.substr(2);
			}
			else result += c;
		}
	}
	return result;
}
}
#endif
