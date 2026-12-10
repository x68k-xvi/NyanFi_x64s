//----------------------------------------------------------------------//
// スコープ離脱時の後始末 (bcc64x 対応)									//
//   Borland の try/__finally は C++ の try/catch と同一関数内に置けない	//
//   ため、RAII で等価な処理を行う。									//
//																		//
//   使い方:															//
//     {																//
//         SCOPE_EXIT( Canvas->Unlock(); );								//
//         ...															//
//     }																//
//   return / 例外のどちらで抜けても後始末が実行される。				//
//----------------------------------------------------------------------//
#ifndef ScopeGuardH
#define ScopeGuardH

template <class F>
class ScopeGuard
{
private:
	F	 f;
	bool active;
public:
	explicit ScopeGuard(F fn) : f(fn), active(true) {}
	~ScopeGuard() { if (active) f(); }
	ScopeGuard(ScopeGuard &&o) : f(o.f), active(o.active) { o.active = false; }
	ScopeGuard(const ScopeGuard &) = delete;
	ScopeGuard & operator=(const ScopeGuard &) = delete;
};

template <class F>
ScopeGuard<F> make_scope_guard(F f) { return ScopeGuard<F>(f); }

#define NF_SG_CAT2(a,b)	a##b
#define NF_SG_CAT(a,b)	NF_SG_CAT2(a,b)
#define SCOPE_EXIT(...)	auto NF_SG_CAT(_nf_scope_guard_, __LINE__) = \
							make_scope_guard([&]() { __VA_ARGS__ })

#endif
