////////////////////////////////////////////////////////////////////////////
//	Module 		: bone_turn.h
//	Created 	: 26.12.2026
//  Modified 	: 26.12.2026
//	Description : Turns of a bone about its own origin, for the callbacks of the bones
////////////////////////////////////////////////////////////////////////////

#pragma once

namespace bone_turn {

IC	Fvector rotated		(Fvector const& vector, Fvector const& axis, float angle)
{
	float const			cosine = _cos(angle);
	Fvector				result = Fvector().mul(vector,cosine);
	result.mad			(Fvector().crossproduct(axis,vector),_sin(angle));
	return				(result.mad(axis,axis.dotproduct(vector)*(1.f - cosine)));
}

IC	void rotate			(Fmatrix& bone, Fvector const& axis, float angle)
{
	bone.i				= rotated(bone.i,axis,angle);
	bone.j				= rotated(bone.j,axis,angle);
	bone.k				= rotated(bone.k,axis,angle);
}

// what looks to one side looks to the other one then
IC	void turn			(Fmatrix& bone, Fvector const& from, Fvector const& to, float weight)
{
	Fvector				axis = Fvector().crossproduct(from,to);
	float const			sine = axis.magnitude();
	if (sine > EPS)
		rotate			(bone,axis.div(sine),weight*atan2f(sine,from.dotproduct(to)));
}

// the shortest way to the turn of another one
IC	void turn			(Fmatrix& bone, Fmatrix const& to, float weight)
{
	Fvector				axis = Fvector().crossproduct(bone.i,to.i);
	axis.add			(Fvector().crossproduct(bone.j,to.j)).add(Fvector().crossproduct(bone.k,to.k));
	float const			sine = axis.magnitude();
	float const			cosine = bone.i.dotproduct(to.i) + bone.j.dotproduct(to.j) + bone.k.dotproduct(to.k) - 1.f;
	if (sine > EPS)
		rotate			(bone,axis.div(sine),weight*atan2f(sine,cosine));
}

} // namespace bone_turn
