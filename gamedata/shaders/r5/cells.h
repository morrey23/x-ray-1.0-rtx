// The smoke that the game keeps in cells of some metres, for all who look through it or light it: CEffect_Wind::SmokeBox. Over a grenade there is a thick
// ball beside, and who runs through it leaves a trace. A cell knows where a wall ends it: smoke does not come through.
static const int3	CELLS	= int3(24, 8, 24);

cbuffer smoke_cells : register(b2)
{
	float3	cells_corner;		// of the first one
	float	cell_size;
	float3	cells_low;			// between these two there is all of it, there is none if they are the wrong way round
	uint	ball_count;
	float3	cells_high;
	uint	stir_count;
	float	thickest;			// of a metre, at 1023
	uint	blast_count;
	float2	cells_unused;
	float	mist_top;			// the fog that lies on the land, CEffect_Fog::Layer: up to this height there is all of it,
	float	mist_soft;			// and in so many metres above that it gets thinner
	float	mist;				// thickness of a metre, 0 is none
	float	mist_unused;
	float4	mist_color;			// in w how many motes of dust hang in it
	float4	balls[8];			// in w how large
	float4	ball_thickness[8];
	float4	stirs[6];			// who runs: in w how wide he is
	float4	stir_ways[6];		// how far he comes in a second
	float4	blasts[4];			// balls of fire: in w how large
	float4	blast_ages[4];		// from 0 to 1, in seconds, and something that is its own
	uint4	cells[1152];		// 10 bits of thickness, 4 of how pale it is, 3 for each side
};

bool has_cells()
{
	return cells_low.x <= cells_high.x;
}

// How much of it lies between its top and that height, if there was one all of it.
float get_mist_sum(float height)
{
	const float above	= height - mist_top;
	return above < 0 ? above : mist_soft * (1 - exp(-above / mist_soft));
}

float get_mist(float3 p)	// of a metre there
{
	return mist * exp(-max(p.y - mist_top, 0) / mist_soft);
}

float get_mist(float3 from, float3 way, float length)	// of all this way
{
	const float up	= way.y * length;
	return abs(up) > 0.01 ? mist * length * (get_mist_sum(from.y + up) - get_mist_sum(from.y)) / up : get_mist(from) * length;
}

// Leaves the part of the way where it is drawn with its waves. False if there is none.
static const float	MIST_FAR	= 80;
bool enter_mist(float3 from, float3 way, inout float2 part)
{
	if (mist <= 0)
		return false;
	const float steep	= way.y > 0 ? max(way.y, 0.0001) : min(way.y, -0.0001);
	const float to		= (mist_top + mist_soft * 4 - from.y) / steep;
	part	= float2(way.y > 0 ? part.x : max(part.x, to), min(way.y > 0 ? min(part.y, to) : part.y, MIST_FAR));
	return part.y > part.x;
}

// Leaves the part of the way that can lead through smoke. False if there is none.
bool enter_cells(float3 from, float3 way, inout float2 part)
{
	if (!has_cells())
		return false;
	const float3 slow	= 1 / ((step(0, way) * 2 - 1) * max(abs(way), 0.00001));
	const float3 a		= (cells_low - from) * slow;
	const float3 b		= (cells_high - from) * slow;
	const float3 first	= min(a, b);
	const float3 last	= max(a, b);
	part	= float2(max(part.x, max(first.x, max(first.y, first.z))), min(part.y, min(last.x, min(last.y, last.z))));
	return part.y > part.x;
}

uint get_cell(int3 place)
{
	if (any(place < 0) || any(place >= CELLS))
		return 0;
	const uint index	= place.x + (place.z + place.y * CELLS.z) * CELLS.x;
	return cells[index >> 2][index & 3];
}

// Of a metre: exp(-thickness) of the light comes out behind it. In y so much of that is the pale smoke of a grenade.
float2 get_thickness(uint cell)
{
	const float share	= (cell & 1023) / 1023.0;
	return share * share * thickest * float2(1, (cell >> 10 & 15) / 15.0);
}

float get_balls(float3 p)
{
	float thickness	= 0;
	for (uint i = 0; i < ball_count; ++i)
		thickness	+= ball_thickness[i].x * smoothstep(1, 0.45, length(p - balls[i].xyz) / balls[i].w);
	return thickness;
}

// Even between the middles of the cells, but where a wall is there it ends. The cells are as large as a room and stand in rows: whoever sees them asks a
// little aside, a shift in parts of a cell, everywhere another one, and never gets behind a wall by that.
float2 get_thickness(float3 p, float3 shift)
{
	static const float SOFT	= 4;		// nearly a metre, a shorter one is seen as a cut
	const float3 at		= (p - cells_corner) / cell_size;
	const int3 place	= int3(floor(at));
	const float3 inside	= at - place;
	const uint cell		= get_cell(place);
	float3 off		= clamp(inside - 0.5 + shift, -1, 1);
	float ends		= 1;
	if (cell)
		for (uint axis = 0; axis < 3; ++axis)
		{
			const uint high	= cell >> (14 + axis * 6) & 7;
			const uint low	= cell >> (17 + axis * 6) & 7;
			if (high < 7)
			{
				ends		*= saturate(((high + 1) / 7.0 - inside[axis]) * SOFT + 0.5);
				off[axis]	= min(off[axis], 0);
			}
			if (low > 0)
			{
				ends		*= saturate((inside[axis] - (low - 1) / 7.0) * SOFT + 0.5);
				off[axis]	= max(off[axis], 0);
			}
		}
	const int3 side		= int3(sign(off));
	const float3 share	= abs(off) * abs(off) * (3 - 2 * abs(off));		// no crease in the middle of a cell
	float2 sum	= 0;
	for (uint i = 0; i < 8; ++i)
	{
		const int3 step		= int3(i & 1, i >> 1 & 1, i >> 2);
		const float3 parts	= lerp(1 - share, share, step);
		const float weight	= parts.x * parts.y * parts.z;
		if (weight > 0)
			sum	+= get_thickness(get_cell(place + side * step)) * weight;
	}
	return sum * ends + get_balls(p);
}

float2 get_thickness(float3 p)
{
	return get_thickness(p, 0);
}

// How much of what is behind it a ball of fire hides, in its middle.
float get_blast_cover(uint number)
{
	return smoothstep(1, 0.35, blast_ages[number].x);
}

// What is left of the sight after so much of the way.
float get_veil(float3 from, float3 way, float length)
{
	static const uint STEPS	= 8;
	float2 part	= float2(0, length);
	float left	= mist > 0 ? exp(-get_mist(from, way, length)) : 1;
	if (!enter_cells(from, way, part))
		return left;
	for (uint k = 0; k < blast_count; ++k)
	{
		const float3 to		= blasts[k].xyz - from;
		const float along	= dot(to, way);
		const float aside	= sqrt(max(dot(to, to) - along * along, 0)) / blasts[k].w;
		left	*= 1 - get_blast_cover(k) * smoothstep(0.95, 0.6, aside) * smoothstep(-0.6, 0.2, (length - along) / blasts[k].w);
	}
	float thickness	= 0;
	for (uint i = 0; i < STEPS; ++i)
		thickness	+= get_thickness(from + way * lerp(part.x, part.y, (i + 0.5) / STEPS)).x;
	return left * exp(-thickness * (part.y - part.x) / STEPS);
}

// And of the light: it is thrown from one side to the other in there, and more of it comes out than one can see through. So the smoke shades itself and what
// is behind it. Few places do for that, but it has to be even between the cells, or their edges would lie on the floor as steps.
float get_shade(float3 from, float3 way, float length)
{
	static const uint STEPS		= 4;
	static const float SHARE	= 0.35;
	float2 part	= float2(0, length);
	const float misty	= mist > 0 ? get_mist(from, way, length) : 0;
	if (!enter_cells(from, way, part))
		return exp(-misty * SHARE);
	float thickness	= 0;
	for (uint i = 0; i < STEPS; ++i)
		thickness	+= get_thickness(from + way * lerp(part.x, part.y, (i + 0.5) / STEPS)).x;
	return exp(-(misty + thickness * (part.y - part.x) / STEPS) * SHARE);
}
