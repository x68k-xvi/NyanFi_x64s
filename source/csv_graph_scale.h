// CsvGraph の座標・軸目盛り。VCL に依存しない。
#ifndef CsvGraphScaleH
#define CsvGraphScaleH
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace CsvGraphScale {
struct Point { int row; long double value; };
struct Axis {
	long double lower = 0, upper = 1;
	std::vector<long double> ticks;
};

inline long double Fraction(long double value, long double lower, long double upper)
{
	if (lower==upper) return 0.5L;
	long double span = upper-lower;
	long double ratio = std::isfinite(span)? (value-lower)/span :
		(value/2-lower/2)/(upper/2-lower/2);
	return (std::max)(0.0L, (std::min)(1.0L, ratio));
}

inline Axis MakeAxis(long double minimum, long double maximum, bool include_zero, int intervals)
{
	Axis result;
	long double lower = minimum, upper = maximum;
	if (include_zero) {
		lower = (std::min)(lower, 0.0L);
		upper = (std::max)(upper, 0.0L);
	}
	if (lower==upper) {
		long double padding = lower==0? 1 : std::fabs(lower)*0.05L;
		if (std::isfinite(lower-padding) && lower-padding<lower) lower -= padding;
		if (std::isfinite(upper+padding) && upper+padding>upper) upper += padding;
		if (lower==upper) {
			long double previous = std::nextafter(lower, -std::numeric_limits<long double>::infinity());
			long double next = std::nextafter(upper, std::numeric_limits<long double>::infinity());
			if (std::isfinite(previous)) lower = previous;
			if (std::isfinite(next)) upper = next;
		}
	}
	result.lower = lower;
	result.upper = upper;
	intervals = (std::max)(2, (std::min)(10, intervals));
	long double raw = upper/intervals-lower/intervals;
	if (raw>0 && std::isfinite(raw)) {
		long double unit = std::pow(10.0L, std::floor(std::log10(raw)));
		long double step = 0;
		for (long double multiple : {1.0L, 2.0L, 2.5L, 5.0L, 10.0L}) {
			if (multiple*unit>=raw) { step = multiple*unit; break; }
		}
		if (step>0 && std::isfinite(step)) {
			long double low_index = std::floor(lower/step);
			long double high_index = std::ceil(upper/step);
			long double nice_lower = low_index*step, nice_upper = high_index*step;
			long double divisions = high_index-low_index;
			if (std::isfinite(nice_lower) && std::isfinite(nice_upper) &&
				nice_lower<=lower && nice_upper>=upper && nice_lower<nice_upper && divisions>=1 && divisions<=20) {
				result.lower = nice_lower;
				result.upper = nice_upper;
				for (int i=0; i<=static_cast<int>(divisions); ++i) {
					long double tick = (low_index+i)*step;
					if (result.ticks.empty() || tick>result.ticks.back()) result.ticks.push_back(tick==0? 0 : tick);
				}
			}
		}
	}
	if (result.ticks.size()<2) {
		result.lower = lower;
		result.upper = upper;
		result.ticks.clear();
		result.ticks.push_back(lower);
		for (int i=1; i<intervals; ++i) {
			long double f = static_cast<long double>(i)/intervals;
			long double tick = lower*(1-f)+upper*f;
			if (tick>result.ticks.back() && tick<upper) result.ticks.push_back(tick);
		}
		result.ticks.push_back(upper);
	}
	return result;
}

// X座標が表す元データ行に最も近い有効な点。欠損行自体は選択しない。
inline int Nearest(const std::vector<Point> &points, long double row)
{
	if (points.empty()) return -1;
	auto found = std::lower_bound(points.begin(), points.end(), row,
		[](const Point &point, long double r) { return point.row<r; });
	if (found==points.begin()) return 0;
	if (found==points.end()) return static_cast<int>(points.size()-1);
	if (row-(found-1)->row<=found->row-row) --found;
	return static_cast<int>(found-points.begin());
}
}
#endif
