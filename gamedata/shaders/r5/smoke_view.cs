// DX12: the smoke as the eye sees it, a volume with billows and torn edges, one pixel for four of the frame: combine.cs lays it over the picture. On the way
// of the eye the places lie the closer the nearer they are; the light at each of them is that of smoke_rays.cs, with the shadows of the walls and of the
// smoke itself in it. It comes out as brightness that the eye sees, in alpha is what is left of all that is behind.
#include "r5\bounce.h"
#include "r5\smoke.h"

static const float3	PALE	= float3(0.66, 0.67, 0.69);		// of a grenade
static const float3	DARK	= float3(0.27, 0.28, 0.30);		// of the powder
static const float	NEAR	= 0.9;		// metres before the eye where it only comes up: a billow is no plate before the face
static const float	THICK_BILLOW	= 1.3;	// thickness of a metre inside of one of a grenade
static const float	PALE_BILLOW	= 4.5;	// at most so many times as thick as it all is on the average: the last of a cloud gets thinner and does not vanish piece by piece
static const float	DARK_BILLOW	= 2.8;	// the same for the powder, that is more even
static const float	SOFT		= 0.105;		// the edge of a billow: smoke has no skin

// The hills of get_hills stand in rows along the axes. Every size of them is turned against the one before, or all the rows together look like bricks.
static const float3x3	TURN	= float3x3(0, 0.8, 0.6, -0.8, 0.36, -0.48, -0.6, -0.48, 0.64);

// The small billows roll round the large ones. All of it drifts, rises and goes with the wind. In bright how light is a billow there: most light comes from
// above, and little of it into the folds.
float get_billows(float3 p, out float bright)
{
	const float3 at		= p - float3(wind.x, 0, wind.y) * time * wind.z * 0.8;
	float3 around, slope, unused;
	const float large	= get_hills(mul(TURN, at * 0.42 + float3(0.03, -0.07, 0.02) * time), around);
	around	= mul(around, TURN);
	const float3 rolled	= mul(TURN, at + around * 0.45);
	const float middle	= get_hills(mul(TURN, rolled * 1.2) + float3(-0.05, -0.16, 0.06) * time, slope);
	slope	= mul(mul(slope, TURN), TURN);
	const float small	= get_hills(mul(TURN, mul(TURN, rolled * 2.9)) + float3(0.10, -0.38, -0.08) * time, unused);
	const float finest	= get_hills(rolled.zxy * 6.7 + float3(-0.21, -0.55, 0.17) * time, unused);
	const float sum		= large * 0.42 + middle * 0.32 + small * 0.17 + finest * 0.09;
	bright	= max(1.1 - 0.9 * (around.y * 0.42 + slope.y * 0.32) - 1.3 * (sum - 0.5), 0.35);		// light goes through it from fold to fold
	return sum;
}

// Where it is thin and where thick, in metres and not in billows: one sees through here and not there. In w how much, the rest is the shift for get_thickness.
float4 get_drifts(float3 p)
{
	float3 slope, other;
	const float3 at		= mul(TURN, p - float3(wind.x, 0, wind.y) * time * wind.z * 0.5);
	const float wide	= get_hills(at * 0.31 + float3(0.02, -0.03, 0.01) * time, slope);
	const float narrow	= get_hills(mul(TURN, at) * 0.83 + float3(-0.03, -0.06, 0.02) * time, other);
	const float much	= smoothstep(0.32, 0.72, wide * 0.65 + narrow * 0.35);
	return float4(mul(slope, TURN) * 0.3 + mul(mul(other, TURN), TURN) * 0.12, lerp(0.06, 1.5, much * much));
}

// As thick as the cells say on the average, but not everywhere the same: there are billows and holes between them, the fewer the more there is of it. So a
// cloud is torn at its edge, and what is left of it hangs in shreds.
float2 get_smoke(float3 p, out float bright)
{
	bright	= 1;
	const float4 drifts	= get_drifts(p);
	float2 thickness	= get_thickness(p, drifts.xyz) * drifts.w;
	if (thickness.x < 0.0002)
		return 0;
	float3 moved	= p;
	for (uint i = 0; i < stir_count; ++i)
	{
		static const float LASTS	= 0.7;		// seconds that the trace stays behind him
		const float3 from	= p - stirs[i].xyz;
		const float ago		= clamp(-dot(from, stir_ways[i].xyz) / dot(stir_ways[i].xyz, stir_ways[i].xyz), 0, LASTS);
		const float3 aside	= from + stir_ways[i].xyz * ago;
		const float much	= exp(-dot(aside, aside) / (stirs[i].w * stirs[i].w)) * (1 - ago / LASTS);
		thickness	*= 1 - 0.7 * much;
		moved		-= stir_ways[i].xyz * much * 0.25;
	}
	const float pale	= thickness.y / thickness.x;
	const float billow	= max(min(thickness.x * lerp(DARK_BILLOW, PALE_BILLOW, pale), lerp(thickest, THICK_BILLOW, pale)), thickness.x * 1.02);
	const float share	= min(thickness.x / billow, 0.97);
	const float edge	= 0.5 - 0.0616 * log(share / (1 - share));		// so much of get_billows is above it
	return smoothstep(edge - SOFT, edge + SOFT, get_billows(moved, bright)) * billow * float2(1, pale);
}

// The fog on the land has no even top: it rises and sinks in slow waves, is torn open in places, and creeps with the wind.
float get_mist_waves(float3 p)
{
	const float3 at		= (p - float3(wind.x, 0, wind.y) * time * (0.3 + wind.z * 4)) * float3(1, 2.4, 1);
	float3 unused;
	const float large	= get_hills(mul(TURN, at * 0.1) + 0.013 * time, unused);
	const float middle	= get_hills(mul(TURN, mul(TURN, at)) * 0.34 - 0.03 * time, unused);
	const float small	= get_hills(mul(TURN, at).zxy * 1.15 + 0.07 * time, unused);
	const float sum		= large * 0.5 + middle * 0.32 + small * 0.18;
	return get_mist(p + float3(0, (0.5 - sum) * min(mist_soft * 3, 6), 0)) * (0.2 + 3.2 * sum * sum);
}

// The light in it. All around there is the same fog, and so the cells of the light would be seen in it as squares: here they run into each other.
float3 get_mist_light(float2 place, float ahead)
{
	float3 light	= 0;
	for (uint i = 0; i < 4; ++i)
	{
		const float2 aside	= float2(i & 1 ? 1 : -1, i & 2 ? 1 : -1) * float2(0.4, 1.1);
		light	+= get_bright(get_smoke(smoke_light, linear_wrap, saturate(place + float2(aside.x * 1.6, aside.y) / SMOKE_CELLS), ahead * (i == 1 || i == 2 ? 1.12 : 0.89)).rgb);
	}
	return light / 4;
}

// What burns goes from white over yellow and orange to a dark ember. It is never pure red. As all light here before it is pressed: squares.
float3 get_fire(float heat)
{
	const float3 glows	= lerp(lerp(float3(1, 0.21, 0.01), float3(1, 0.42, 0.045), saturate(heat * 2.6 - 0.5)), float3(1, 0.8, 0.38), saturate(heat * 1.9 - 0.85));
	return glows * heat * heat * heat * 5;		// brighter than that it is one white spot, the folds are not seen
}

// A ball of fire on the way of the eye. It is made of puffs with sharp folds between them: the soot lies on the puffs, the heat is seen in the folds, longer
// than anywhere else. The larger it is, the slower it cools down; what is left is a puff of soot that thins out. In begins where it is.
float4 get_blast(uint number, float3 way, float far, float start, float3 light, out float begins)
{
	static const uint STEPS	= 32;
	static const float COOLS	= 3.6;		// how fast a ball of a metre loses its heat
	const float4 ball	= blasts[number];
	const float age		= blast_ages[number].x;
	const float seconds	= blast_ages[number].y;
	const float3 own	= float3(blast_ages[number].z, 3.1, 7.7);
	begins	= 1e9;
	const float3 to		= ball.xyz - eye;
	const float along	= dot(to, way);
	const float inside	= pow(ball.w * 1.35, 2) - dot(to, to) + along * along;
	if (inside <= 0)
		return float4(0, 0, 0, 1);
	const float first	= max(along - sqrt(inside), 0);
	const float last	= min(along + sqrt(inside), far);
	if (last <= first)
		return float4(0, 0, 0, 1);
	begins	= first;
	const float step	= (last - first) / STEPS;
	const float hot		= exp(-seconds * COOLS / sqrt(ball.w));
	// How much of it hides what is behind goes down evenly. Its thickness alone would not: a thick ball stays as it is almost to the end and then goes out.
	const float hides	= get_blast_cover(number);
	const float thick	= min(-log(max(1 - hides, 0.0001)) * 1.8, 16) / ball.w;
	const float soot	= lerp(0.04, 0.5, smoothstep(0.25, 0.7, age));		// the light of the fire comes from inside, not on its skin: it is black till that is out
	const float torn	= age * age * 0.35;		// it is eaten from its edge, the edge gets softer
	float4 seen	= float4(0, 0, 0, 1);
	for (uint i = 0; i < STEPS && seen.a > 0.01; ++i)
	{
		const float3 from	= (eye + way * (first + step * (i + start)) - ball.xyz) / ball.w;
		float3 slope, other;
		const float3 at		= mul(TURN, from * 1.9 + own - float3(0, seconds * 0.7, 0));
		const float large	= get_hills(at, slope);
		const float3 rolled	= mul(TURN, at + slope * 0.4);
		const float middle	= get_hills(rolled * 2.3 - float3(0, 0, seconds * 1.1), other);
		const float small	= get_hills(mul(TURN, rolled + other * 0.12) * 5.1 - float3(0, 0, seconds * 1.6), other);
		const float finest	= get_hills(mul(TURN, mul(TURN, rolled)) * 11.3, other);
		const float puffs	= saturate((abs(large - 0.5) * 0.46 + abs(middle - 0.5) * 0.3 + abs(small - 0.5) * 0.16 + abs(finest - 0.5) * 0.08) * 4.2);
		const float deep	= 0.42 + 0.72 * puffs - length(from * float3(1, 0.92, 1));		// under the skin of the puff
		const float much	= smoothstep(torn, torn + 0.1 + age * 0.5, deep);
		if (much <= 0)
			continue;
		const float heat	= saturate(hot * (1.7 - 1.5 * puffs + deep * 0.8));
		const float stays	= exp(-much * thick * step);
		const float bright	= max(1.1 - slope.z * 0.5, 0.3) * lerp(0.45, 1.1, puffs);
		seen.rgb	+= seen.a * (1 - stays) * (get_fire(heat) + light * bright * DARK * soot);
		seen.a		*= stays;
	}
	return seen;
}

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= extent))
		return;
	const float2 size	= get_size();
	const int2 pixel	= get_view_pixel(id.xy, size);
	const float3 path	= get_way_from_eye(pixel, size);
	const float far		= length(path);
	const float3 way	= path / far;
	const float ahead	= dot(way, normalize(get_way_from_eye(0.5, 0.5)));
	float4 seen	= float4(0, 0, 0, 1);
	const float end	= depth[pixel] < HUD ? 0 : depth[pixel] < 1 ? far : 1000;
	float2 part		= float2(0, end);
	float2 misty	= part;
	const bool has_mist		= enter_mist(eye, way, misty);
	const bool has_smoke	= enter_cells(eye, way, part);
	if (has_mist)
		part	= has_smoke ? float2(min(part.x, misty.x), max(part.y, misty.y)) : misty;
	if (has_mist || has_smoke)
	{
		const float start	= frac(get_noise(id.xy) + moment * 0.61803399);
		const uint steps	= layer * 3 / 2;
		float before	= 0;
		float4 fires[4];
		float begins[4];
		for (uint k = 0; k < 4; ++k)
		{
			fires[k]	= float4(0, 0, 0, 1);
			begins[k]	= 1e9;
			if (k < blast_count)
				fires[k]	= get_blast(k, way, part.y, start, get_bright(get_smoke(smoke_light, linear_wrap, (pixel + 0.5) / size, max(dot(blasts[k].xyz - eye, way), 0.5) * ahead).rgb), begins[k]);
		}
		for (uint i = 0; i < steps && seen.a > 0.01; ++i)
		{
			const float next	= pow((i + 1.0) / steps, 1.5);		// the last of them must not leap over a billow, or the net of get_noise is seen in it
			const float t		= part.x + (part.y - part.x) * lerp(before, next, start);
			for (uint n = 0; n < blast_count; ++n)
				if (t >= begins[n] || i + 1 == steps)
				{
					seen.rgb	+= seen.a * fires[n].rgb;
					seen.a		*= fires[n].a;
					fires[n]	= float4(0, 0, 0, 1);
				}
			float bright			= 1;
			const float2 thickness	= has_smoke ? get_smoke(eye + way * t, bright) * smoothstep(0.1, NEAR, t) : 0;
			const float waves		= has_mist && t < misty.y ? get_mist_waves(eye + way * t) : 0;
			const float all			= thickness.x + waves;
			if (all > 0)
			{
				const float stays	= exp(-all * (part.y - part.x) * (next - before));
				const float2 place	= (pixel + 0.5) / size;
				float3 thrown	= 0;
				if (thickness.x > 0)
					thrown	+= get_bright(get_smoke(smoke_light, linear_wrap, place, t * ahead).rgb) * bright * lerp(DARK, PALE, thickness.y / thickness.x) * thickness.x;
				if (waves > 0)
					thrown	+= get_mist_light(place, t * ahead) * mist_color.rgb * waves;
				seen.rgb	+= seen.a * (1 - stays) * thrown / all;
				seen.a		*= stays;
			}
			before	= next;
		}
	}
	// farther away the waves are too small to be seen
	const float begin	= has_mist ? misty.y : 0;
	if (mist > 0 && end > begin)
	{
		const float stays	= exp(-get_mist(eye + way * begin, way, end - begin));
		seen.rgb	+= seen.a * (1 - stays) * get_mist_light((pixel + 0.5) / size, min(end, SMOKE_FAR) * ahead) * mist_color.rgb;
		seen.a		*= stays;
	}
	smoke_view_out[id.xy]	= seen;
}
