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

	bool							Born			(Item& item, EKind kind) const;
	void							Look			(Item& item) const;
	void							Move			(Item& item, float dt) const;
	void							UpdateStrength	();
	void							UpdateItems		();
	void							UpdateDust		();
	static bool						IsOpen			(const Fvector& place);		// to the sky
	void							UpdateSound		();

	static const SKind				kinds	[KINDS];

	FactoryPtr<IWindRender>			m_pRender;
	xr_vector<Item>					items;
	xr_vector<Dust>					dust;
	ref_sound						snd_Ambient;
	Fvector							m_direction;
	Fvector2						m_travelled;	// how far the gusts have come, along x and z
	float							m_begin;		// where in its course the weather's wind was at the start
};

extern ENGINE_API float				ps_wind_speed;	// instead of the weather's, below zero is the weather

#endif //WindH
