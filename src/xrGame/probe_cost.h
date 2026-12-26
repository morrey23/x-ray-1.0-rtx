// PROBE : what the parts of the fight cost, once in five seconds. PROBE_COST("name") measures till the end of the block
#pragma once
struct PROBE_cost
{
	enum { count = 24 };
	static LPCSTR &name(u32 i)	{ static LPCSTR names[count]; return names[i]; }
	static float &sum(u32 i)	{ static float sums[count]; return sums[i]; }
	static float &peak(u32 i)	{ static float peaks[count]; return peaks[i]; }
	static u32 &calls(u32 i)	{ static u32 numbers[count]; return numbers[i]; }
	static u32 index(LPCSTR what)	{ u32 i = 0; while ((i + 1 < count) && name(i) && xr_strcmp(name(i), what)) ++i; name(i) = what; return i; }

	u32 m_index; CTimer m_timer;
	PROBE_cost(u32 i) : m_index(i)	{ m_timer.Start(); }
	~PROBE_cost()	{ float const ms = 1000.f*m_timer.GetElapsed_sec(); sum(m_index) += ms; peak(m_index) = _max(peak(m_index), ms); ++calls(m_index); }

	static void tell()
	{
		static u32 time = Device.dwTimeGlobal, frame = Device.dwFrame; static float worst = 0.f; worst = _max(worst, Device.fTimeDelta);
		if (Device.dwTimeGlobal < time + 5000) return;
		float const seconds = float(Device.dwTimeGlobal - time)/1000.f; string1024 text = "";
		for (u32 i = 0; (i < count) && name(i); ++i) { string128 one; sprintf_s(one, " | %s %.1f ms/s %d max %.1f", name(i), sum(i)/seconds, calls(i), peak(i)); strcat_s(text, one); sum(i) = peak(i) = 0.f; calls(i) = 0; }
		Msg("PROBE_COST %.0f fps, the longest frame %.0f ms%s", float(Device.dwFrame - frame)/seconds, 1000.f*worst, text);
		time = Device.dwTimeGlobal; frame = Device.dwFrame; worst = 0.f;
	}
};
#define PROBE_COST(what) static u32 const PROBE_cost_index = PROBE_cost::index(what); PROBE_cost PROBE_cost_here(PROBE_cost_index)
