#pragma once

class CObject;
class IKinematics;

// How deep a weapon is in the clothes of the one who holds it, and the shortest way out of them. The skin of the model tells it : the shapes for bullets are
// the same for a jacket and for an exoskeleton. The skin and the weapon are measured once for a model, the rest is arithmetic

namespace weapon_room {

static float const		s_max_shift		= .12f;	// of the weapon, and of a hand from where the animation has it

// round a bone, by slices along it and by sectors
struct skin {
	u16					m_bone;
	int					m_first;			// slice
	int					m_count;
	float				m_max_radius;
	xr_vector<float>	m_radii;
};

struct surface {
	xr_vector<Fvector>	m_points;
	int					m_first;			// slice along the barrel
	xr_vector<Fvector2>	m_heights;			// the lowest and the highest point of it

	bool				get_heights		(float along, Fvector2& result) const;
};

xr_vector<skin> const&	get_skin		(CObject& owner);
surface const&			get_surface		(CObject& weapon);

// both as they are in this frame, everything is in the frame of the owner
class contact {
	struct part {
		skin const*		m_skin;
		Fmatrix			m_inverse;			// to the frame of the bone
		u32				m_count;			// of the points that may come to it
	};

	struct point {
		Fvector			m_position;			// in the frame of the bone
		float			m_allowed;			// so deep it may lie in the clothes
	};

	xr_vector<part>		m_parts;
	xr_vector<point>	m_points;			// part after part
	Fvector				m_forward;			// out of the clothes, or along the barrel if it is at his eye
	Fvector				m_right;
	Fvector				m_up;
	float				m_turn_factor;		// how much worse a way to the side is

public:
						contact			(CObject& owner, CObject& weapon, Fmatrix const& place, bool strapped);
	float				depth			(Fvector const& shift, float enough = flt_max) const;	// what is allowed is not counted, no matter how much deeper than enough it is
	Fvector				way_out			(Fvector const& used) const;	// the same way a little farther is better than another one, it would go to and fro
};

} // namespace weapon_room
