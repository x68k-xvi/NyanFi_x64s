// BitmapView の座標とファイル範囲。すべて終端を含まない区間で扱う。
#ifndef BitmapViewDataH
#define BitmapViewDataH
#include <algorithm>
#include <cstdint>
#include <limits>

namespace BitmapViewData {
using Size = std::uint64_t;
struct Range { Size begin = 0, end = 0; };
struct Pixels { int begin = 0, end = 0; };
enum class ByteClass { Null, Control, Printable, Other };

inline ByteClass Classify(unsigned value)
{
	if (value==0) return ByteClass::Null;
	if (value<0x20 || value==0x7f) return ByteClass::Control;
	return value<=0x7e? ByteClass::Printable : ByteClass::Other;
}
inline Size Rows(Size size, unsigned width)
{
	return width? size/width+(size%width!=0) : 0;
}
inline bool ValidZoom(int zoom) { return zoom==1 || zoom==2 || zoom==4 || zoom==8; }
inline std::int64_t Offset(int x, int y, unsigned width, unsigned zoom, Size size)
{
	if (x<0 || y<0 || width==0 || zoom==0 || static_cast<Size>(x)/zoom>=width) return -1;
	Size offset = static_cast<Size>(y)/zoom*width+static_cast<unsigned>(x)/zoom;
	return offset<size && offset<=static_cast<Size>((std::numeric_limits<std::int64_t>::max)())?
		static_cast<std::int64_t>(offset) : -1;
}
inline Range Loaded(Size top, Size size, Size file_size)
{
	if (top>=file_size) return {file_size, file_size};
	return {top, top+(std::min)(size, file_size-top)};
}
inline Range Visible(Size size, unsigned width, unsigned zoom, int x, int y, int view_width, int view_height)
{
	if (!size || !width || !zoom || x<0 || y<0 || view_width<=0 || view_height<=0) return {};
	Size first_column = static_cast<Size>(x)/zoom;
	Size last_column = (std::min)(static_cast<Size>(width),
		(static_cast<Size>(x)+view_width+zoom-1)/zoom);
	if (first_column>=last_column) return {};
	Size first = static_cast<Size>(y)/zoom*width+first_column;
	Size last_row = (static_cast<Size>(y)+view_height-1)/zoom;
	Size end = last_row*width+last_column;
	return {(std::min)(first, size), (std::min)(end, size)};
}
inline Pixels ToPixels(Range range, Size file_size, int height)
{
	if (!file_size || height<=0) return {};
	range.begin = (std::min)(range.begin, file_size);
	range.end = (std::min)(range.end, file_size);
	if (range.begin>=range.end) return {};
	int begin = static_cast<int>(static_cast<long double>(range.begin)/file_size*height);
	int end = static_cast<int>(static_cast<long double>(range.end)/file_size*height);
	begin = (std::max)(0, (std::min)(height-1, begin));
	end = (std::max)(begin+1, (std::min)(height, end));
	return {begin, end};
}
inline std::int64_t MapAddress(int y, int height, Size file_size)
{
	if (y<0 || height<=0 || y>=height || file_size==0) return -1;
	// 掛け算によるオーバーフローや浮動小数点の端数誤差を避ける。
	Size address = file_size/static_cast<unsigned>(height)*static_cast<unsigned>(y) +
		(file_size%static_cast<unsigned>(height)*static_cast<unsigned>(y))/static_cast<unsigned>(height);
	address -= address%16;
	return address<file_size && address<=static_cast<Size>((std::numeric_limits<std::int64_t>::max)())?
		static_cast<std::int64_t>(address) : -1;
}
}
#endif
