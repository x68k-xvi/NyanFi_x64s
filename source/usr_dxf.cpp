//----------------------------------------------------------------------//
// NyanFi                                                                //
//  ASCII DXF 簡易プレビュー                                               //
//----------------------------------------------------------------------//
#include "usr_dxf.h"
#include "usr_wic.h"
#include <vector>
#include <cmath>
#include <string>
#include <cstdlib>

#pragma package(smart_init)

namespace
{
struct DxfPair
{
	int code;
	UnicodeString value;
};

struct DxfPoint
{
	double X, Y;
	DxfPoint(double x, double y) : X(x), Y(y) {}
};

struct DxfShape
{
	enum Type { Line, Polyline, Circle, Arc, Text, Insert } type;
	std::vector<DxfPoint> points;
	double radius = 0;
	double start_angle = 0;
	double end_angle = 0;
	UnicodeString text;
	UnicodeString layer = L"0";
	double text_height = 0;
	bool is_mtext = false;
	int attachment = 1;
	double text_angle = 0;
	double scale_x = 1, scale_y = 1;
};

struct DxfBlock
{
	UnicodeString name;
	double base_x = 0, base_y = 0;
	std::vector<DxfShape> shapes;
};

bool is_valid_utf8(const std::vector<BYTE> &bytes)
{
	if (bytes.size()>=3 && bytes[0]==0xef && bytes[1]==0xbb && bytes[2]==0xbf) return true;
	bool has_multibyte = false;
	for (BYTE value : bytes) if (value>=0x80) { has_multibyte = true; break; }
	return has_multibyte && ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
		reinterpret_cast<LPCCH>(bytes.data()), static_cast<int>(bytes.size()), NULL, 0)>0;
}

int get_dxf_codepage(const std::vector<BYTE> &bytes)
{
	// AutoCAD 2007 以前のヘッダーが ANSI_932 を保持したまま、本文だけ UTF-8 の
	// DXF が存在するため、妥当な UTF-8 はヘッダーより優先する。
	if (is_valid_utf8(bytes)) return CP_UTF8;
	std::string raw(bytes.begin(), bytes.end());
	std::string::size_type header = raw.find("$DWGCODEPAGE");
	if (header!=std::string::npos) {
		std::string::size_type ansi = raw.find("ANSI_", header);
		if (ansi!=std::string::npos) {
			int codepage = atoi(raw.c_str()+ansi+5);
			if (codepage>0) return codepage;
		}
	}
	return ::GetACP();
}

bool read_pairs(UnicodeString fnam, std::vector<DxfPair> &pairs)
{
	try {
		auto stream = std::make_unique<TFileStream>(fnam, fmOpenRead | fmShareDenyNone);
		if (stream->Size<=0 || stream->Size>32*1024*1024) return false;
		std::vector<BYTE> bytes(static_cast<size_t>(stream->Size));
		stream->ReadBuffer(bytes.data(), static_cast<int>(bytes.size()));
		int codepage = get_dxf_codepage(bytes);
		auto lines = std::make_unique<TStringList>();
		if (codepage==CP_UTF8) lines->LoadFromFile(fnam, TEncoding::UTF8);
		else {
			auto encoding = std::unique_ptr<TEncoding>(TEncoding::GetEncoding(codepage));
			lines->LoadFromFile(fnam, encoding.get());
		}
		if ((lines->Count & 1)!=0) return false;
		pairs.reserve(lines->Count/2);
		for (int i=0; i<lines->Count; i+=2) {
			UnicodeString code = lines->Strings[i].Trim();
			if (code.IsEmpty()) return false;
			int n = code.ToIntDef(-1000000);
			if (n==-1000000) return false;
			pairs.push_back({n, lines->Strings[i+1].TrimRight()});
		}
		return !pairs.empty();
	}
	catch (...) {
		return false;
	}
}

double get_number(const std::vector<DxfPair> &pairs, size_t begin, size_t end, int code, double def = 0)
{
	for (size_t i=begin; i<end; ++i)
		if (pairs[i].code==code) return StrToFloatDef(pairs[i].value, def);
	return def;
}

UnicodeString get_text(const std::vector<DxfPair> &pairs, size_t begin, size_t end)
{
	UnicodeString result;
	for (size_t i=begin; i<end; ++i)
		if (pairs[i].code==1 || pairs[i].code==3) result += pairs[i].value;
	return result;
}

UnicodeString get_layer(const std::vector<DxfPair> &pairs, size_t begin, size_t end)
{
	for (size_t i=begin; i<end; ++i)
		if (pairs[i].code==8 && !pairs[i].value.IsEmpty()) return pairs[i].value;
	return L"0";
}

std::vector<UnicodeString> get_hidden_layers(const std::vector<DxfPair> &pairs)
{
	std::vector<UnicodeString> hidden;
	bool in_layers=false;
	for (size_t i=0; i<pairs.size();) {
		if (pairs[i].code!=0) { ++i; continue; }
		size_t begin=i+1, end=begin;
		while (end<pairs.size() && pairs[end].code!=0) ++end;
		if (SameText(pairs[i].value, L"TABLE")) {
			in_layers=false;
			for (size_t j=begin; j<end; ++j)
				if (pairs[j].code==2 && SameText(pairs[j].value, L"LAYER")) in_layers=true;
		}
		else if (SameText(pairs[i].value, L"ENDTAB")) in_layers=false;
		else if (in_layers && SameText(pairs[i].value, L"LAYER")) {
			UnicodeString name;
			for (size_t j=begin; j<end; ++j) if (pairs[j].code==2) { name=pairs[j].value; break; }
			int flags=static_cast<int>(get_number(pairs, begin, end, 70));
			int color=static_cast<int>(get_number(pairs, begin, end, 62, 7));
			if (!name.IsEmpty() && ((flags & 3)!=0 || color<0)) hidden.push_back(name);
		}
		i=end;
	}
	return hidden;
}

UnicodeString plain_mtext(const UnicodeString &text)
{
	UnicodeString result;
	for (int i=1; i<=text.Length(); ++i) {
		wchar_t c=text[i];
		if (c==L'^' && i<text.Length() && text[i+1]==L'J') {
			result+=L'\n';
			++i;
			continue;
		}
		if (c==L'{' || c==L'}') continue;
		if (c!=L'\\' || i==text.Length()) { result+=c; continue; }
		wchar_t command=text[++i];
		if (command==L'P') result+=L'\n';
		else if (command==L'~') result+=L' ';
		else if (command==L'\\' || command==L'{' || command==L'}') result+=command;
		else if (command==L'L' || command==L'l' || command==L'O' || command==L'o' || command==L'K' || command==L'k') continue;
		else {
			int end=i+1;
			while (end<=text.Length() && text[end]!=L';') ++end;
			if (end<=text.Length()) i=end;
			else { result+=L'\\'; result+=command; }
		}
	}
	return result;
}

void add_bounds(double x, double y, double &min_x, double &min_y, double &max_x, double &max_y)
{
	min_x = std::min(min_x, x); min_y = std::min(min_y, y);
	max_x = std::max(max_x, x); max_y = std::max(max_y, y);
}

int round_to_int(double value)
{
	return static_cast<int>(std::floor(value + 0.5));
}

void add_shape_bounds(const DxfShape &shape, double &min_x, double &min_y, double &max_x, double &max_y)
{
	if (shape.type==DxfShape::Circle) {
		if (!shape.points.empty()) {
			const DxfPoint &p = shape.points[0];
			add_bounds(p.X-shape.radius, p.Y-shape.radius, min_x, min_y, max_x, max_y);
			add_bounds(p.X+shape.radius, p.Y+shape.radius, min_x, min_y, max_x, max_y);
		}
	}
	else if (shape.type==DxfShape::Arc && !shape.points.empty()) {
		const DxfPoint &p = shape.points[0];
		const double pi = 3.14159265358979323846;
		auto add_angle = [&](double angle) {
			double radians = angle*pi/180.0;
			add_bounds(p.X+shape.radius*cos(radians), p.Y+shape.radius*sin(radians),
				min_x, min_y, max_x, max_y);
		};
		add_angle(shape.start_angle);
		add_angle(shape.end_angle);
		double sweep = shape.end_angle-shape.start_angle;
		if (sweep<0) { sweep=fmod(sweep, 360.0); if (sweep<0) sweep+=360.0; }
		for (int angle=0; angle<360; angle+=90) {
			double offset=fmod(angle-shape.start_angle, 360.0);
			if (offset<0) offset+=360.0;
			if (sweep>=360.0 || offset<=sweep) add_angle(angle);
		}
	}
	else {
		for (const DxfPoint &p : shape.points) add_bounds(p.X, p.Y, min_x, min_y, max_x, max_y);
	}
}

// 制御点とノットを持つ2D有理Bスプラインをポリラインに変換する。
bool spline_to_polyline(const std::vector<DxfPair> &pairs, size_t begin, size_t end, DxfShape &shape)
{
	int degree=static_cast<int>(get_number(pairs, begin, end, 71, -1));
	int control_count=static_cast<int>(get_number(pairs, begin, end, 73, -1));
	int knot_count=static_cast<int>(get_number(pairs, begin, end, 72, -1));
	if (degree<1 || degree>10 || control_count<=degree || control_count>4096 ||
		knot_count!=control_count+degree+1) return false;
	std::vector<double> knots, weights;
	std::vector<DxfPoint> control;
	bool pending_x=false;
	double x=0;
	for (size_t i=begin; i<end; ++i) {
		int code=pairs[i].code;
		if (code==40) knots.push_back(StrToFloatDef(pairs[i].value, 0));
		else if (code==41) weights.push_back(StrToFloatDef(pairs[i].value, 0));
		else if (code==10) { x=StrToFloatDef(pairs[i].value, 0); pending_x=true; }
		else if (code==20 && pending_x) {
			control.push_back(DxfPoint(x, StrToFloatDef(pairs[i].value, 0))); pending_x=false;
		}
	}
	if (static_cast<int>(control.size())!=control_count || static_cast<int>(knots.size())!=knot_count ||
		(!weights.empty() && static_cast<int>(weights.size())!=control_count)) return false;
	if (weights.empty()) weights.assign(control_count, 1.0);
	for (size_t i=0; i<knots.size(); ++i)
		if (!std::isfinite(knots[i]) || (i>0 && knots[i]<knots[i-1])) return false;
	for (int i=0; i<control_count; ++i)
		if (!std::isfinite(control[i].X) || !std::isfinite(control[i].Y) ||
			!std::isfinite(weights[i]) || weights[i]<=0) return false;
	if (knots[degree]>=knots[control_count]) return false;

	struct WeightedPoint { double x, y, w; };
	std::vector<WeightedPoint> work(degree+1);
	const int subdivisions=(degree==1)? 1 : 8;
	const size_t max_points=32768;
	for (int span=degree; span<control_count; ++span) {
		if (knots[span]>=knots[span+1]) continue;
		for (int step=0; step<=subdivisions; ++step) {
			if (step==0 && !shape.points.empty()) continue;
			if (shape.points.size()>=max_points) return false;
			double u=knots[span]+(knots[span+1]-knots[span])*step/subdivisions;
			for (int j=0; j<=degree; ++j) {
				int index=span-degree+j;
				work[j]={control[index].X*weights[index], control[index].Y*weights[index], weights[index]};
			}
			for (int r=1; r<=degree; ++r) for (int j=degree; j>=r; --j) {
				int index=span-degree+j;
				double denominator=knots[index+degree-r+1]-knots[index];
				double alpha=(denominator>0)? (u-knots[index])/denominator : 0;
				work[j].x=(1-alpha)*work[j-1].x+alpha*work[j].x;
				work[j].y=(1-alpha)*work[j-1].y+alpha*work[j].y;
				work[j].w=(1-alpha)*work[j-1].w+alpha*work[j].w;
			}
			if (!(work[degree].w>0)) return false;
			shape.points.push_back(DxfPoint(work[degree].x/work[degree].w, work[degree].y/work[degree].w));
		}
	}
	return shape.points.size()>1;
}

bool parse_entities(const std::vector<DxfPair> &pairs, std::vector<DxfShape> &shapes)
{
	bool in_entities = false;
	for (size_t i=0; i<pairs.size();) {
		if (pairs[i].code!=0) { ++i; continue; }
		UnicodeString name = pairs[i].value.UpperCase();
		if (name==L"SECTION" && i+1<pairs.size() && pairs[i+1].code==2) {
			in_entities = SameText(pairs[i+1].value, L"ENTITIES");
			i += 2; continue;
		}
		if (name==L"ENDSEC") { in_entities = false; ++i; continue; }
		if (!in_entities) { ++i; continue; }

		size_t begin = i+1, end = begin;
		while (end<pairs.size() && pairs[end].code!=0) ++end;
		if (get_number(pairs, begin, end, 60)==1) { i=end; continue; }
		UnicodeString layer=get_layer(pairs, begin, end);
		if (name==L"INSERT") {
			DxfShape s; s.type=DxfShape::Insert; s.layer=layer;
			for (size_t j=begin; j<end; ++j) if (pairs[j].code==2) { s.text=pairs[j].value; break; }
			s.points.push_back(DxfPoint(get_number(pairs, begin, end, 10), get_number(pairs, begin, end, 20)));
			s.scale_x=get_number(pairs, begin, end, 41, 1);
			s.scale_y=get_number(pairs, begin, end, 42, 1);
			s.text_angle=get_number(pairs, begin, end, 50);
			if (!s.text.IsEmpty()) shapes.push_back(s);
		}
		else if (name==L"LINE") {
			DxfShape s; s.type = DxfShape::Line; s.layer=layer;
			s.points.push_back(DxfPoint(get_number(pairs, begin, end, 10), get_number(pairs, begin, end, 20)));
			s.points.push_back(DxfPoint(get_number(pairs, begin, end, 11), get_number(pairs, begin, end, 21)));
			shapes.push_back(s);
		}
		else if (name==L"SPLINE") {
			DxfShape s; s.type=DxfShape::Polyline; s.layer=layer;
			if (spline_to_polyline(pairs, begin, end, s)) shapes.push_back(std::move(s));
		}
		else if (name==L"LWPOLYLINE") {
			DxfShape s; s.type = DxfShape::Polyline; s.layer=layer;
			bool closed = (static_cast<int>(get_number(pairs, begin, end, 70)) & 1)!=0;
			for (size_t j=begin; j<end; ++j) if (pairs[j].code==10) {
				double y = 0;
				if (j+1<end && pairs[j+1].code==20) y = StrToFloatDef(pairs[j+1].value, 0);
				s.points.push_back(DxfPoint(StrToFloatDef(pairs[j].value, 0), y));
			}
			if (closed && s.points.size()>2) s.points.push_back(s.points.front());
			if (s.points.size()>1) shapes.push_back(s);
		}
		else if (name==L"POLYLINE") {
			DxfShape s; s.type = DxfShape::Polyline; s.layer=layer;
			bool closed = (static_cast<int>(get_number(pairs, begin, end, 70)) & 1)!=0;
			i = end;
			while (i<pairs.size() && pairs[i].code==0 && SameText(pairs[i].value, L"VERTEX")) {
				size_t vb=i+1, ve=vb; while (ve<pairs.size() && pairs[ve].code!=0) ++ve;
				s.points.push_back(DxfPoint(get_number(pairs, vb, ve, 10), get_number(pairs, vb, ve, 20)));
				i=ve;
			}
			if (closed && s.points.size()>2) s.points.push_back(s.points.front());
			if (s.points.size()>1) shapes.push_back(s);
			if (i<pairs.size() && pairs[i].code==0 && SameText(pairs[i].value, L"SEQEND")) { ++i; while (i<pairs.size() && pairs[i].code!=0) ++i; }
			continue;
		}
		else if (name==L"CIRCLE" || name==L"ARC") {
			DxfShape s; s.type = (name==L"CIRCLE")? DxfShape::Circle : DxfShape::Arc;
			s.layer=layer;
			s.points.push_back(DxfPoint(get_number(pairs, begin, end, 10), get_number(pairs, begin, end, 20)));
			s.radius = get_number(pairs, begin, end, 40);
			s.start_angle = get_number(pairs, begin, end, 50);
			s.end_angle = get_number(pairs, begin, end, 51);
			if (s.radius>0) shapes.push_back(s);
		}
		else if (name==L"TEXT" || name==L"MTEXT") {
			DxfShape s; s.type = DxfShape::Text; s.layer=layer;
			s.points.push_back(DxfPoint(get_number(pairs, begin, end, 10), get_number(pairs, begin, end, 20)));
			s.is_mtext = (name==L"MTEXT");
			s.text = get_text(pairs, begin, end); s.text_height = get_number(pairs, begin, end, 40);
			if (s.is_mtext) {
				s.text=plain_mtext(s.text);
				s.attachment=static_cast<int>(get_number(pairs, begin, end, 71, 1));
				s.text_angle=get_number(pairs, begin, end, 50);
				for (size_t j=begin; j<end; ++j) if (pairs[j].code==11) {
					double x=get_number(pairs, begin, end, 11), y=get_number(pairs, begin, end, 21);
					if (x!=0 || y!=0) s.text_angle=atan2(y,x)*180.0/3.14159265358979323846;
					break;
				}
			}
			if (!s.text.IsEmpty()) shapes.push_back(s);
		}
		i = end;
	}
	return !shapes.empty();
}

void transform_shape(DxfShape &shape, double tx, double ty, double sx, double sy, double angle)
{
	double radians = angle*3.14159265358979323846/180.0;
	double cs = cos(radians), sn = sin(radians);
	for (DxfPoint &point : shape.points) {
		double x = point.X*sx, y = point.Y*sy;
		point.X = x*cs-y*sn+tx;
		point.Y = x*sn+y*cs+ty;
	}
	if (shape.type==DxfShape::Circle || shape.type==DxfShape::Arc) {
		shape.radius *= std::max(fabs(sx), fabs(sy));
		shape.start_angle += angle;
		shape.end_angle += angle;
	}
	if (shape.type==DxfShape::Text) { shape.text_height *= std::max(fabs(sx), fabs(sy)); shape.text_angle += angle; }
}

bool parse_blocks(const std::vector<DxfPair> &pairs, std::vector<DxfBlock> &blocks)
{
	bool in_blocks = false;
	for (size_t i=0; i<pairs.size();) {
		if (pairs[i].code!=0) { ++i; continue; }
		if (SameText(pairs[i].value, L"SECTION") && i+1<pairs.size() && pairs[i+1].code==2) {
			in_blocks = SameText(pairs[i+1].value, L"BLOCKS"); i+=2; continue;
		}
		if (SameText(pairs[i].value, L"ENDSEC")) { in_blocks=false; ++i; continue; }
		if (!in_blocks || !SameText(pairs[i].value, L"BLOCK")) { ++i; continue; }

		size_t header_begin=i+1, header_end=header_begin;
		while (header_end<pairs.size() && pairs[header_end].code!=0) ++header_end;
		UnicodeString name = get_text(pairs, header_begin, header_end);
		for (size_t j=header_begin; j<header_end; ++j) if (pairs[j].code==2) { name=pairs[j].value; break; }
		size_t content_begin=header_end, content_end=content_begin;
		while (content_end<pairs.size() && !(pairs[content_end].code==0 && SameText(pairs[content_end].value, L"ENDBLK"))) ++content_end;
		if (!name.IsEmpty() && content_begin<content_end) {
			std::vector<DxfPair> entity_pairs = {{0, L"SECTION"}, {2, L"ENTITIES"}};
			entity_pairs.insert(entity_pairs.end(), pairs.begin()+content_begin, pairs.begin()+content_end);
			entity_pairs.push_back({0, L"ENDSEC"});
			DxfBlock block; block.name=name;
			block.base_x=get_number(pairs, header_begin, header_end, 10);
			block.base_y=get_number(pairs, header_begin, header_end, 20);
			parse_entities(entity_pairs, block.shapes);
			if (!block.shapes.empty()) blocks.push_back(std::move(block));
		}
		i=(content_end<pairs.size())? content_end+1 : content_end;
	}
	return !blocks.empty();
}

struct DxfTransform
{
 double tx, ty, sx, sy, angle, base_x, base_y;
};

bool expand_inserts(const std::vector<DxfShape> &input, const std::vector<DxfBlock> &blocks,
	std::vector<DxfShape> &output, std::vector<size_t> &active, std::vector<DxfTransform> &transforms,
	size_t &visited, const std::vector<UnicodeString> &hidden_layers, const UnicodeString &parent_layer)
{
	const size_t max_items=500000, max_depth=32;
	for (const DxfShape &item : input) {
		if (++visited>max_items) return false;
		UnicodeString layer=SameText(item.layer, L"0")? parent_layer : item.layer;
		bool hidden=false;
		for (const UnicodeString &name : hidden_layers) if (SameText(name, layer)) { hidden=true; break; }
		if (hidden) continue;
		if (item.type!=DxfShape::Insert) {
			DxfShape shape=item;
			for (size_t n=transforms.size(); n>0; --n) {
				const DxfTransform &t=transforms[n-1];
				for (DxfPoint &p : shape.points) { p.X-=t.base_x; p.Y-=t.base_y; }
				transform_shape(shape, t.tx, t.ty, t.sx, t.sy, t.angle);
			}
			output.push_back(std::move(shape));
			continue;
		}
		for (size_t i=0; i<blocks.size(); ++i) if (SameText(blocks[i].name, item.text)) {
			if (active.size()>=max_depth || std::find(active.begin(), active.end(), i)!=active.end()) return false;
			active.push_back(i);
			transforms.push_back({item.points[0].X, item.points[0].Y, item.scale_x, item.scale_y,
				item.text_angle, blocks[i].base_x, blocks[i].base_y});
			bool ok=expand_inserts(blocks[i].shapes, blocks, output, active, transforms, visited, hidden_layers, layer);
			transforms.pop_back(); active.pop_back();
			if (!ok) return false;
			break;
		}
	}
	return true;
}
}

void DXF_get_info(UnicodeString fnam, TStringList *lst)
{
	if (fnam.IsEmpty() || !lst) return;
	try {
		auto stream=std::make_unique<TFileStream>(fnam, fmOpenRead | fmShareDenyNone);
		int count=static_cast<int>(std::min<__int64>(stream->Size, 256*1024));
		if (count<=0) return;
		std::vector<BYTE> bytes(count);
		stream->ReadBuffer(bytes.data(), count);
		const char binary_signature[]="AutoCAD Binary DXF\r\n\x1a";
		const size_t sig_len=sizeof(binary_signature)-1;
		if (bytes.size()>=sig_len && std::equal(binary_signature, binary_signature+sig_len, bytes.begin())) {
			lst->Add(L"DXF形式: バイナリ（簡易表示非対応）");
			return;
		}
		int codepage=get_dxf_codepage(bytes);
		std::unique_ptr<TEncoding> encoding(TEncoding::GetEncoding(codepage));
		TBytes buf; buf.Length=count;
		for (int i=0; i<count; ++i) buf[i]=bytes[i];
		auto lines=std::make_unique<TStringList>();
		lines->Text=encoding->GetString(buf);
		bool in_header=false, found_header=false;
		UnicodeString version, declared_codepage, saved_by, units;
		for (int i=0; i+3<lines->Count; i+=2) {
			UnicodeString code=lines->Strings[i].Trim();
			UnicodeString value=lines->Strings[i+1].Trim();
			if (code==L"0" && SameText(value, L"SECTION") && lines->Strings[i+2].Trim()==L"2") {
				in_header=SameText(lines->Strings[i+3].Trim(), L"HEADER");
				if (in_header) found_header=true;
				continue;
			}
			if (code==L"0" && SameText(value, L"ENDSEC")) { if (in_header) break; in_header=false; }
			if (!in_header || code!=L"9") continue;
			UnicodeString next_code=lines->Strings[i+2].Trim();
			UnicodeString next_value=lines->Strings[i+3].Trim();
			if (SameText(value, L"$ACADVER") && next_code==L"1") version=next_value;
			else if (SameText(value, L"$DWGCODEPAGE") && next_code==L"3") declared_codepage=next_value;
			else if (SameText(value, L"$LASTSAVEDBY") && next_code==L"1") saved_by=next_value;
			else if (SameText(value, L"$INSUNITS") && next_code==L"70") units=next_value;
		}
		if (!found_header) return;
		lst->Add(L"DXF形式: ASCII");
		if (!version.IsEmpty()) lst->Add(L"DXFバージョン: " + version);
		if (!declared_codepage.IsEmpty()) lst->Add(L"DXFコード(宣言): " + declared_codepage);
		if (!units.IsEmpty()) {
			int n=units.ToIntDef(-1);
			const wchar_t *unit = (n==0)? L"単位なし" : (n==1)? L"インチ" : (n==2)? L"フィート" :
				(n==4)? L"ミリメートル" : (n==5)? L"センチメートル" : (n==6)? L"メートル" : nullptr;
			lst->Add(L"DXF単位: " + (unit? UnicodeString(unit) : units));
		}
		if (!saved_by.IsEmpty()) lst->Add(L"DXF最終保存者: " + saved_by);
	}
	catch (...) {
		// 情報取得に失敗してもファイルの基本情報は表示する。
	}
}

bool DXF_load_preview(UnicodeString fnam, Graphics::TBitmap *o_bmp, int img_type, TColor bg_color)
{
	if (fnam.IsEmpty() || !o_bmp) return false;
	std::vector<DxfPair> pairs;
	std::vector<DxfShape> shapes;
	if (!read_pairs(fnam, pairs)) return false;
	std::vector<DxfShape> entities;
	parse_entities(pairs, entities);
	std::vector<DxfBlock> blocks;
	parse_blocks(pairs, blocks);
	std::vector<size_t> active;
	std::vector<DxfTransform> transforms;
	std::vector<UnicodeString> hidden_layers=get_hidden_layers(pairs);
	size_t visited=0;
	if (!expand_inserts(entities, blocks, shapes, active, transforms, visited, hidden_layers, L"0")) return false;
	if (shapes.empty()) return false;

	double min_x = 1e100, min_y = 1e100, max_x = -1e100, max_y = -1e100;
	for (const DxfShape &shape : shapes) add_shape_bounds(shape, min_x, min_y, max_x, max_y);
	if (!(min_x<=max_x && min_y<=max_y)) return false;
	double span_x = std::max(1.0, max_x-min_x), span_y = std::max(1.0, max_y-min_y);
	int longest = (img_type==WICIMG_THUMBNAIL)? 512 : 2048;
	double aspect = span_x/span_y;
	int width = (aspect>=1)? longest : std::max(1, static_cast<int>(longest*aspect));
	int height = (aspect>=1)? std::max(1, static_cast<int>(longest/aspect)) : longest;
	const int margin = std::max(12, longest/40);
	width = std::max(width, margin*2+1); height = std::max(height, margin*2+1);
	double scale = std::min(1.0*(width-margin*2)/span_x, 1.0*(height-margin*2)/span_y);
	auto map_point = [=](const DxfPoint &p) { return TPoint(round_to_int(margin+(p.X-min_x)*scale), round_to_int(height-margin-(p.Y-min_y)*scale)); };

	try {
		o_bmp->PixelFormat = pf24bit;
		o_bmp->SetSize(width, height);
		TCanvas *canvas = o_bmp->Canvas;
		canvas->Brush->Color = (bg_color==Graphics::clNone)? clWhite : bg_color;
		canvas->FillRect(Rect(0, 0, width, height));
		COLORREF rgb = ColorToRGB(canvas->Brush->Color);
		double luminance = (GetRValue(rgb)*0.3 + GetGValue(rgb)*0.59 + GetBValue(rgb)*0.11) / 255.0;
		TColor foreground = (luminance<0.5)? clWhite : clBlack;
		canvas->Pen->Color = foreground; canvas->Pen->Width = std::max(1, round_to_int(scale/500.0));
		canvas->Font->Color = foreground;
		for (const DxfShape &s : shapes) {
			if (s.type==DxfShape::Line || s.type==DxfShape::Polyline) {
				if (s.points.size()<2) continue;
				TPoint p = map_point(s.points[0]); canvas->MoveTo(p.X, p.Y);
				for (size_t i=1; i<s.points.size(); ++i) { p=map_point(s.points[i]); canvas->LineTo(p.X, p.Y); }
			}
			else if (s.type==DxfShape::Circle) {
				TPoint a=map_point(DxfPoint(s.points[0].X-s.radius, s.points[0].Y+s.radius));
				TPoint b=map_point(DxfPoint(s.points[0].X+s.radius, s.points[0].Y-s.radius));
				canvas->Ellipse(a.X, a.Y, b.X, b.Y);
			}
			else if (s.type==DxfShape::Arc) {
				double end=s.end_angle; while (end<s.start_angle) end+=360;
				int steps=std::max(4, static_cast<int>((end-s.start_angle)/4));
				for (int i=0; i<=steps; ++i) {
					double r=(s.start_angle+(end-s.start_angle)*i/steps)*3.14159265358979323846/180.0;
					TPoint p=map_point(DxfPoint(s.points[0].X+s.radius*cos(r), s.points[0].Y+s.radius*sin(r)));
					if (i==0) canvas->MoveTo(p.X,p.Y); else canvas->LineTo(p.X,p.Y);
				}
			}
			else if (s.type==DxfShape::Text) {
				TPoint p=map_point(s.points[0]);
				int font_height = (img_type==WICIMG_THUMBNAIL)
					? std::max(1, round_to_int(std::max(0.0, s.text_height)*scale))
					: std::max(8, round_to_int(std::max(1.0, s.text_height)*scale));
				canvas->Font->Height=-font_height;
				if (!s.is_mtext) { canvas->TextOut(p.X, p.Y+canvas->Font->Height, s.text); continue; }
				auto lines=std::make_unique<TStringList>();
				lines->Text=s.text;
				int line_height=canvas->TextHeight(L"Ag");
				int text_width=0;
				for (int i=0; i<lines->Count; ++i) text_width=std::max(text_width, canvas->TextWidth(lines->Strings[i]));
				int attachment=(s.attachment>=1 && s.attachment<=9)? s.attachment : 1;
				int column=(attachment-1)%3, row=(attachment-1)/3;
				double xoff=-text_width*column/2.0, yoff=-line_height*lines->Count*row/2.0;
				double radians=s.text_angle*3.14159265358979323846/180.0;
				double cs=cos(radians), sn=sin(radians);
				LOGFONTW lf = {};
				if (::GetObjectW(canvas->Font->Handle, sizeof(lf), &lf)) {
					lf.lfEscapement=lf.lfOrientation=round_to_int(s.text_angle*10);
					HFONT font=::CreateFontIndirectW(&lf);
					if (font) {
						HDC dc=canvas->Handle;
						HGDIOBJ previous=::SelectObject(dc, font);
						int old_mode=::SetBkMode(dc, TRANSPARENT);
						COLORREF old_color=::SetTextColor(dc, ColorToRGB(foreground));
						for (int i=0; i<lines->Count; ++i) {
							double x=xoff+(text_width-canvas->TextWidth(lines->Strings[i]))*column/2.0;
							double y=yoff+i*line_height;
							UnicodeString line=lines->Strings[i];
							::TextOutW(dc, p.X+round_to_int(x*cs+y*sn), p.Y+round_to_int(-x*sn+y*cs), line.c_str(), line.Length());
						}
						::SetTextColor(dc, old_color); ::SetBkMode(dc, old_mode);
						::SelectObject(dc, previous); ::DeleteObject(font);
					}
				}
			}
		}
		return true;
	}
	catch (...) { return false; }
}
