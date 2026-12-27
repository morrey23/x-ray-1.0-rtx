// Wind.h: the wind, beside the rain.

#ifndef WindH
#define WindH
#pragma once

#include "../Include/xrRender/FactoryPtr.h"
#include "../Include/xrRender/WindRender.h"

// How hard the wind blows at a place, how far a plant leans in it, what flies in it and how it sounds.
// Its strength is CEnvironment::wind_strength_factor: the weather leads it from here, and the game may raise it.
class ENGINE_API CEffect_Wind
{
	friend class dxWindRender;
public:
									CEffect_Wind	();
									~CEffect_Wind	();

	void							OnFrame			();
	void							Render			();		// what flies, among the surfaces of the scene
	void							RenderDust		();		// over all of them

	const Fvector&					GetDirection	() const	{ return m_direction; }
	// How far it has come since the start, along x and z.
	const Fvector2&					GetTravelled	() const	{ return m_travelled; }
	// Metres a second there and now: the gusts travel over the land with the wind.
	float							GetSpeed		(const Fvector& place) const;
	// How far a plant of that height is pushed aside for every metre above the ground, along x and z.
	Fvector2						GetLean			(const Fvector& place, float height) const;
	// How far flames or smoke that rise from there have been taken at that height.
	Fvector							GetDrift		(const Fvector& from, float height) const;
	u32								GetItemCount	() const	{ return items.size(); }
	// What a bullet knocks out of a wall or of the ground. The name of the material is that of the game.
	void							AddDust			(const Fvector& place, const Fvector& normal, LPCSTR material);
	// The gas of the powder before a muzzle: much is 0 after a single shot and 1 in a long burst.
	void							AddSmoke		(const Fvector& place, const Fvector& way, float much);
	// What stays of it in the air, as much as after so many shots of a rifle. What goes on to come out for some seconds is the pale smoke of a grenade.
	void							AddSmoke		(const Fvector& place, float shots, float time = 0.f);
	void							BlowSmoke		(const Fvector& place, float radius);		// away from there, by a blast
	void							AddBlast		(const Fvector& place, float radius, float shots);		// a ball of fire that grows, rises and becomes smoke, as much as of so many shots
	// How much of the sight gets through the smoke on this way: 1 is clear.
	float							GetClear		(const Fvector& from, const Fvector& to) const;
	u32								GetSmokeCount	() const	{ return smoke.size(); }
	u32								GetDustCount	() const	{ return dust.size(); }

	// The smoke around the eye for a renderer that draws it as a volume: the constants of cells.h in the shaders of R5.
	struct	SmokeBox
	{
		enum						{ WIDTH = 24, HEIGHT = 8, CELLS = WIDTH * HEIGHT * WIDTH, BALLS = 8, STIRS = 6, BLASTS = 4 };
		Fvector						corner;			// of the first cell
		float						cell;			// metres
		Fvector						low;			// between these two there is all of it, there is none if they are the wrong way round
		u32							ball_count;
		Fvector						high;
		u32							stir_count;
		float						most;			// thickness of a metre of it, at 1023 in a cell
		u32							blast_count;
		float						unused	[2];
		float						mist_top;		// CEffect_Fog::Layer
		float						mist_soft;
		float						mist;
		float						unused_too;
		Fvector4					mist_color;
		Fvector4					balls	[BALLS];	// at the grenades: where, and how large
		Fvector4					ball_thickness	[BALLS];	// of a metre, in x
		Fvector4					stirs	[STIRS];	// who runs through it: where, and how wide he is
		Fvector4					stir_ways	[STIRS];	// and how far he comes in a second
		Fvector4					blasts	[BLASTS];	// where the fire is now, and how large
		Fvector4					blast_ages	[BLASTS];	// in x from 0 to 1, in y the seconds, in z something that is its own
		u32							cells	[CELLS];	// x goes first, then z: 10 bits of thickness, 4 of how pale it is, 3 for each side: where it ends there
	};
	void							FillSmoke		(SmokeBox& box, const Fvector& eye);
	bool							IsSmokeVolume	() const;	// somebody draws it so, no puffs have to stand for it
	bool							HasBlast		(const Fvector& place) const;	// a ball of fire is there now

private:
	enum	EKind					{ kLeaf, kPaper, kStraw, kPlate, kTwig, KINDS };
	struct	SKind;					// how that kind behaves
	struct	Item
	{
		Fvector						P;
		Fvector						speed;
		Fvector						axis;			// it turns round this one, level with the ground
		float						angle;
		float						turn;			// how it lies, seen from above
		float						size;			// half of its side
		float						age;
		float						life;
		float						floor;			// height of what is under it
		float						climb;			// and how fast that changes on its way
		float						look_in;		// seconds until it looks at the floor again
		EKind						kind;
		u32							picture;		// of four, if its texture holds so many
		bool						lies;
	};
	struct	Dust
	{
		Fvector						P;
		Fvector						speed;			// of its own, beside the wind
		Fvector						color;
		float						size;
		float						spread;			// how fast it grows
		float						drag;			// that takes both of these away
		float						drift;			// how much of the wind takes it along
		float						turn;
		float						alpha;			// where it is thickest,
		float						come;			// and after how many seconds
		float						age;
		float						life;
	};
	enum							{ SIDES = 6 };	// of a cell
	struct	SSide;					// where it leads
	struct	Smoke					// in one of the cells that the space is cut into
	{
		Fvector						P;				// a free place there: the smoke has come to it
		float						amount;			// how much sight a metre of it takes, as long as it is thin
		float						pale;			// so much of that is out of a grenade
		float						before;			// both at the step before: what is seen goes evenly from there to here
		float						pale_before;
		float						gain;			// what the cells around give and take in this step
		float						pale_gain;
		float						room	[SIDES];	// from P to a wall that closes the side, flt_max as long as none is known
		u8							asked;			// a bit for each side: a ray has looked there
		u8							walls;			// and nothing gets through
		bool						is_open;		// to the sky
	};
	struct	Source					// a grenade: a ball of thick smoke grows over it and feeds the cells
	{
		Fvector						P;
		float						shots;			// in a second
		float						age;
		float						life;			// of what comes out, the ball fades after it
		float						rain;			// how much of it falls there, 0 under a roof
	};

	struct	Blast
	{
		Fvector						P;
		float						radius;			// of all the fire, a moment later
		float						shots;			// so much smoke comes out of it while it cools down
		float						age;
	};

	bool							Born			(Item& item, EKind kind) const;
	void							Look			(Item& item) const;
	void							Move			(Item& item, float dt) const;
	void							UpdateStrength	();
	void							UpdateItems		();
	void							UpdateDust		();
	void							UpdateSmoke		();
	void							SpreadSmoke		();
	void							ShowSmoke		();
	Smoke*							FindSmoke		(const Fvector& place);		// the cell there, a new one if there is none; NULL if there are too many
	Smoke*							FindNext		(u64 cell, Smoke& from, u32 side, float flow, int& rays);
	static u64						GetCell			(const Fvector& place);
	float							GetStepPart		() const;					// how much of the time of a step has gone since the last one
	float							GetThickness	(const Smoke& in) const;	// of a metre of it
	float							GetThickness	(const Fvector& place) const;	// between the middles of the cells, as get_thickness of cells.h
	static float					GetThickness	(const Source& ball);
	static Fvector4					GetBall			(const Source& source);		// its middle and its radius
	static void						Move			(Smoke& from, Smoke& to, float flow);
	static bool						HasDoor			(const Fvector& from, const Fvector& to, int& rays);
	static bool						IsOpen			(const Fvector& place);		// to the sky
	void							UpdateSound		();

	static const SKind				kinds	[KINDS];
	static const SSide				sides	[SIDES];

	FactoryPtr<IWindRender>			m_pRender;
	xr_vector<Item>					items;
	xr_vector<Dust>					dust;
	ref_sound						snd_Ambient;
	Fvector							m_direction;
	Fvector2						m_travelled;	// how far the gusts have come, along x and z
	float							m_begin;		// where in its course the weather's wind was at the start
	xr_map<u64, Smoke>				smoke;			// by GetCell
	xr_vector<Source>				sources;
	xr_vector<Blast>				blasts;
	float							m_smoke_in;		// seconds until it moves again
	u32								m_volume_frame;	// Device.dwFrame that a renderer last took it as a volume in
};

extern ENGINE_API float				ps_wind_speed;	// instead of the weather's, below zero is the weather
extern ENGINE_API float				ps_smoke_amount;	// how thick the smoke of the shots becomes, 0 is none that stays

#endif //WindH
