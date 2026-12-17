#ifndef CharInfoDataH
#define CharInfoDataH
#include <string>
#ifdef __BORLANDC__
#include <System.SysUtils.hpp>
#include <memory>
#endif
namespace CharInfoData {
inline bool Scalar(unsigned value) { return value<=0x10ffff && !(value>=0xd800 && value<=0xdfff); }
inline int CodePoint(unsigned first,unsigned second=0)
{
 if(first>=0xd800 && first<=0xdbff)
  return second>=0xdc00 && second<=0xdfff?0x10000+((first-0xd800)<<10)+second-0xdc00:-1;
 return Scalar(first)?static_cast<int>(first):-1;
}
#ifdef __BORLANDC__
inline bool TryEncode(const System::UnicodeString &text,int codepage,System::Sysutils::TBytes &bytes)
{
 try {
  std::unique_ptr<System::Sysutils::TEncoding> enc(System::Sysutils::TEncoding::GetEncoding(codepage));
  bytes=enc->GetBytes(text);
  return enc->GetString(bytes)==text;
 } catch (...) { return false; }
}
#endif
enum class Result { None, Valid, Invalid };
inline Result ParseReference(const std::wstring &text,unsigned &value)
{
 size_t start=0,end=text.size(); unsigned base=16; size_t exact=0;
 if(text.compare(0,2,L"&#")==0) {
  if(end<4 || text.back()!=L';') return Result::Invalid;
  start=2; --end; base=10;
  if(text[start]==L'x' || text[start]==L'X') {base=16;++start;}
 } else if(text.compare(0,2,L"\\u")==0 || text.compare(0,2,L"\\U")==0) {
  start=2; exact=text[1]==L'u'?4:8;
 } else return Result::None;
 if(start==end || (exact && end-start!=exact)) return Result::Invalid;
 unsigned n=0;
 for(size_t i=start;i<end;++i) {
  wchar_t c=text[i]; unsigned digit=c>=L'0' && c<=L'9'?c-L'0':c>=L'a' && c<=L'f'?c-L'a'+10:c>=L'A' && c<=L'F'?c-L'A'+10:99;
  if(digit>=base || n>(0x10ffff-digit)/base) return Result::Invalid;
  n=n*base+digit;
 }
 if(!Scalar(n)) return Result::Invalid;
 value=n;return Result::Valid;
}
}
#endif
