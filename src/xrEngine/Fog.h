// Fog.h: the fog that lies on the land, beside that of the weathers.

#ifndef FogH
#define FogH
#pragma once

// A morning without a sun has a fog, every day another one: none, one that fills only the low places, or one that nobody sees through. And after a hot
// day the smoke of a far fire may come over the Zone. The day of the game says which it is, so it is the same after a load. A heavy rain hides the land as well.
// Where no sky is seen, under the earth, stands an air that nobody has let out for twenty years.
class ENGINE_API CEffect_Fog
{
public:
	// Up to its top there is all of it, above that it gets thinner.
	struct	Layer
	{
		float						top;			// height in the world
		float						soft;			// metres in which it gets thinner
		float						thickness;		// of a metre: exp(-thickness) of the sight gets through, 0 is none
		Fvector						color;			// of what it throws back
		float						motes;			// how many of them hang in it and flash under a lamp, 1 is the most
	};

									CEffect_Fog		();

	void							OnFrame			(u32 day, float time);	// after the weather of the frame is mixed, in seconds of the day
	const Layer&					GetLayer		() const	{ return m_layer; }
	// How much of the sight gets through on this way: 1 is clear.
	float							GetClear		(const Fvector& from, const Fvector& to) const;

private:
	enum							{ GRID = 5 };	// places along a side of it, where the ground is asked for
	void							UpdateFloor		();
	void							UpdateOpen		();

	Layer							m_layer;
	float							m_floor;		// how high the low places around the eye lie
	float							m_open;			// share of the ways up from the eye that lead to the sky: under the earth there is none
	float							m_heights	[GRID * GRID];	// flt_max where there is no ground
	int								m_corner	[2];	// of the grid, in steps
	u32								m_next;			// of m_heights to ask for
	bool							m_is_known;		// all of them have been asked for once
};

extern ENGINE_API int				ps_fog_kind;	// instead of the day's: 0 none, 1 low, 2 thick, 3 smoke of a fire, 4 a heavy rain, 5 the stale air of a cellar; below zero is the day

#endif //FogH
