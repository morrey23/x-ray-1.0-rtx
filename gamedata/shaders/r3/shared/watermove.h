#ifndef _WATERMOVE_H
#define _WATERMOVE_H

#ifndef ROOT		// the shaders of R5 have it in a buffer of their own, forward.h
uniform float4	water_wind;		// where it blows to along x and z, how hard from 0 to 1, seconds
#endif

float4	watermove	(float4 P)	{
	float3 	wave1	= float3(0.11f,0.13f,0.07f)*W_POSITION_SHIFT_SPEED	;
	float 	dh	= sin  	(timers.x+dot((float3)P,wave1))			;
			P.y	+= dh * W_POSITION_SHIFT_HEIGHT * (0.2f + 3.f*water_wind.z)	;
	return 	P	;
}

//	The normal of the water in the world. Nt is that of the ripples in tangent space, place is x and z in the world.
//	Without wind it is all but a mirror; the gusts run over it as patches, and the waves go with the wind, the long ones faster.
float3	calc_waves	(float3 Nt, float3x3 to_world, float2 place)	{
	float2	way		= water_wind.xy;
	float2	aside	= float2( -way.y, way.x );
	float	seconds	= water_wind.w;
	float	gust	= sin( dot( place, way )*0.13f - seconds*0.9f + 1.7f*sin( dot( place, aside )*0.11f + seconds*0.13f ) );
	float	force	= water_wind.z*(1.f + 0.5f*gust);

	Nt.xy	*= 0.12f + 1.3f*force;
	float3	N		= normalize( mul( to_world, Nt ) );

	//	of deep water: length and speed belong together
	static const float4	waves[5]	= {		// how much aside, radians a metre, steepness, where it begins
		float4(  0.10f,  1.3f, 0.055f, 0.0f ), float4( -0.35f,  2.3f, 0.060f, 1.9f ), float4(  0.45f,  3.9f, 0.055f, 4.1f ),
		float4( -0.15f,  6.7f, 0.050f, 2.7f ), float4(  0.70f, 11.3f, 0.040f, 5.3f )
	};
	float2	slope	= 0;
	for (int i=0; i<5; ++i)
	{
		float2	to		= normalize( way + aside*waves[i].x );
		slope	+= to*waves[i].z*cos( dot( place, to )*waves[i].y - seconds*sqrt( 9.8f*waves[i].y ) + waves[i].w );
	}
	N.xz	-= slope*force*1.6f;
	return	normalize( N );
}
float2	watermove_tc	(float2 base, float2 P, float amp)	{
	float2 	wave1	= 	float2	(0.2111f,0.2333f)*amp	;
	float 	angle 	= 	timers.z + dot (P,wave1)	;
	float 	du	= 	sin  	(angle);
	float 	dv	= 	cos  	(angle);
		return	(base + amp*float2(du,dv));
}

float3	waterrefl	(out float amount, float3 P, float3 N)	{
	float3 	v2point	= normalize	(P-eye_position);
	float3	vreflect= reflect	(v2point, N);
	float 	fresnel	= (.5f + .5f*dot(vreflect,v2point));
			amount	= 1 - fresnel*fresnel;			// 0=full env, 1=no env
	return	vreflect;
}

#endif
