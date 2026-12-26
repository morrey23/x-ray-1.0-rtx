////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_manager.h
//	Created 	: 25.02.2003
//  Modified 	: 19.11.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker animation manager
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "stalker_animation_pair.h"
#include "stalker_animation_script.h"
#include "ai_monster_space.h"
#include "graph_engine_space.h" 
#include "ai/stalker/ai_stalker_space.h"

class CMotionDef;
class CBlend;
class CAI_Stalker;
class CWeapon;
class CMissile;
class CPropertyStorage;
class CStalkerAnimationData;

namespace weapon_room {
	struct surface;
} // namespace weapon_room

class CStalkerAnimationManager {
public:
	typedef xr_deque<CStalkerAnimationScript>					SCRIPT_ANIMATIONS;
	typedef MonsterSpace::EMovementDirection					EMovementDirection;
	typedef MonsterSpace::EBodyState							EBodyState;
	typedef GraphEngineSpace::_solver_value_type				_value_type;
	typedef GraphEngineSpace::_solver_condition_type			_condition_type;
	typedef CStalkerAnimationPair::BLEND_ID						BLEND_ID;
	typedef BLEND_ID											ANIMATION_ID;

private:
	const CStalkerAnimationData		*m_data_storage;
	SCRIPT_ANIMATIONS				m_script_animations;

private:
	CStalkerAnimationPair			m_global;
	CStalkerAnimationPair			m_head;
	CStalkerAnimationPair			m_torso;
	CStalkerAnimationPair			m_sign;		// of the leader to the others, only the torso plays it
	CStalkerAnimationPair			m_legs;
	CStalkerAnimationPair			m_script;

private:
	u32								m_direction_start;
	EMovementDirection				m_current_direction;
	EMovementDirection				m_target_direction;

private:
	EMovementDirection				m_previous_speed_direction;
	u32								m_change_direction_time;
	mutable int						m_looking_back;

private:
	int								m_crouch_state_config;
	int								m_crouch_state;
	bool							m_no_move_actual;
	u32								m_move_time;			// when his body moved for the last time

private:
	CAI_Stalker						*m_object;
	IRenderVisual					*m_visual;
	IKinematicsAnimated				*m_skeleton_animated;

private:
	CWeapon							*m_weapon;
	CMissile						*m_missile;

private:
	bool							m_call_script_callback;
	bool							m_call_global_callback;
	bool							m_start_new_script_animation;

#ifdef USE_HEAD_BONE_PART_FAKE
private:
	u32								m_script_bone_part_mask;
	u32								m_torso_bone_part_mask;
#endif // USE_HEAD_BONE_PART_FAKE

private:
	float							m_previous_speed;
	float							m_target_speed;
	float							m_last_non_zero_speed;
	bool							m_special_danger_move;
	MotionID						m_wanted_torso;
	u32								m_wanted_torso_time;

public:
	typedef fastdelegate::FastDelegate<MotionID (bool&)>	AnimationSelector;
	typedef fastdelegate::FastDelegate<void ()>				AnimationCallback;
	typedef fastdelegate::FastDelegate<void (CBlend*)>		AnimationModifier;

private:
	AnimationSelector				m_global_selector;
	AnimationCallback				m_global_callback;
	AnimationModifier				m_global_modifier;
	bool							m_global_hand_usage;	// as of a script animation : the left hand is busy, the weapon is held by the right one

public:
	struct callback_params {
		Fmatrix const*				m_rotation;
		CAI_Stalker const*			m_object;

							callback_params	()
		{
			invalidate				();
		}

		inline	void		invalidate		()
		{
			m_rotation				= 0;
			m_object				= 0;
		}
	}; // struct callback_params

private:
	callback_params					m_spine_params;
	callback_params					m_shoulder_params;
	callback_params					m_head_params;

private:
	float							m_barrel_lift;			// the angle that the arms are raised by, there is a wall before the barrel
	u32								m_barrel_wall_time;		// when it was there for the last time
	Fmatrix							m_barrel_rotation;		// of the arms, by it

private:
	struct arm {
		CStalkerAnimationManager	*m_manager;
		float						m_side;					// 1 the left one, -1 the right one
		u16							m_bones[3];				// the upper arm, the forearm and the hand
		Fvector						m_offsets[2];			// of the forearm and of the hand, in the frame of the bone before them
		Fmatrix						m_hand;					// in the animation, in the frame of the forearm
		Fmatrix						m_place;				// somebody wants the hand there, in the world
		float						m_weight;
		float						m_hang;					// so strong the elbow is drawn to where it hangs by itself
		bool						m_follows;				// the weapon that is moved out of the clothes : not to a place, but from where the animation has the hand
		Fvector						m_shift;				// by so much, in the frame of the object
		Fmatrix						m_animation;			// the place of the hand in the animation, in the frame of the object
		Fvector						m_offset;				// from there to the hand of the bones that are laid out now
		u32							m_time;					// when he has said it

		float						weight					() const;	// it fades when he is silent
		Fmatrix						place					() const;	// in the frame of the object
		void						find_animation			(Fmatrix const& upper_arm);
		bool						has						(CBoneInstance const* bone, u32 index) const;	// it is what will be drawn
	};

	arm								m_arms[StalkerSpace::eHandCount];
	u16								m_neck_bone;

private:
			void					init_arms				();
	static	void					callback_upper_arm		(CBoneInstance* bone);
	static	void					callback_forearm		(CBoneInstance* bone);
	static	void					callback_hand			(CBoneInstance* bone);

public:
			float					reach					(StalkerSpace::EHand hand, Fmatrix const& place, float weight, float hang = 1.f);

private:
	Fvector							m_weapon_shift;			// out of the clothes, in the frame of the chest
	Fvector							m_weapon_target;		// where it goes
	float							m_weapon_depth;			// so deep it stays in the clothes there
	bool							m_weapon_strapped;		// in the last frame
	u32								m_weapon_touch_time;	// when the clothes were there for the last time
	u32								m_weapon_search_time;
	float							m_forend_lift;			// of the left hand, to the forend of this very weapon
	float							m_left_hold;			// the part of the left hand that is on the weapon

private:
			bool					find_forend				(Fmatrix const& weapon, weapon_room::surface const& surface, float& lift) const;
			float					out_of_reach			(StalkerSpace::EHand hand, Fvector const& place) const;
			void					follow					(StalkerSpace::EHand hand, Fvector const& shift);

public:
			void					update_weapon_shift		();
			Fvector					weapon_shift			() const;

private:
	IC		bool					strapped				() const;

public:
	IC		bool					standing				() const;

private:
	IC		void					fill_object_info		();
	IC		bool					free_hands				();
	IC		u32						object_slot				() const;
	IC		EBodyState				body_state				() const;

private:
			bool					need_look_back			() const;

private:
			MotionID				aim_animation			(const u32 &slot, const xr_vector<CAniVector> &animation, const u32 &index) const;
			MotionID				run_animation			(const u32 &slot, const xr_vector<CAniVector> &animation) const;
			MotionID				no_object_animation		(const EBodyState &body_state) const;
			MotionID				unknown_object_animation(u32 slot, const EBodyState &body_state) const;
			MotionID				weapon_animation		(u32 slot, const EBodyState &body_state);
			MotionID				missile_animation		(u32 slot, const EBodyState &body_state);

private:
	IC		float					legs_switch_factor		() const;
			void					legs_assign_direction	(float switch_factor, const EMovementDirection &direction);
			void					legs_process_direction	(float yaw);
			float					legs_mixed_speed		();
			EMovementDirection		legs_direction			(float yaw, bool started);
			MotionID				legs_move_animation		();
			MotionID				legs_no_move_animation	();

private:
			MotionID				global_critical_hit		();

private:
			MotionID				assign_head_animation	();
			MotionID				assign_torso_animation	();
			MotionID				steady_torso_animation	(const MotionID &wanted);	// that one, or the one that he holds till he has wanted it long enough
			MotionID				assign_sign_animation	();
			MotionID				assign_legs_animation	();
	const CStalkerAnimationScript	&assign_script_animation();

public:
			float					legs_turned_part		();
			float					legs_speed				(float path_speed);
			bool					can_sprint				();
			MotionID				assign_global_animation	(bool &animation_movement_controller);
	IC		bool					non_script_need_update	() const;

private:
	IC		bool 					script_callback			() const;
	IC		bool					need_update				() const;
	IC		void 					update_tracks			();

private:
	IC		void					play_script_impl		();
			bool 					play_script				();

private:
	IC		void					play_global_impl		(const MotionID &animation, bool const &animation_movement_controller);
			bool 					play_global				();

private:
	IC		void 					play_head				();
	IC		void 					play_torso				();
			bool 					play_sign				();
			void 					play_legs				();
			void 					update_impl				();

private:
	static	void					global_play_callback	(CBlend *blend);
	static	void					head_play_callback		(CBlend *blend);
	static	void					torso_play_callback		(CBlend *blend);
	static	void					legs_play_callback		(CBlend *blend);
	static	void					script_play_callback	(CBlend *blend);

public:
									CStalkerAnimationManager(CAI_Stalker *object);
	virtual	void					reinit					();
	virtual	void					reload					();
	virtual void					update					();
			void					play_fx					(float power_factor, int fx_index);
			void 					play_delayed_callbacks	();
			void					end_interrupted			();

public:
			void					add_script_animation	(LPCSTR animation, bool hand_usage = false, bool use_movement_controller = false);
			void					add_script_animation	(LPCSTR animation, bool hand_usage, Fvector position, Fvector rotation, bool local_animation);
	IC		void					clear_script_animations	();
	IC		void					pop_script_animation	();
	IC		const SCRIPT_ANIMATIONS	&script_animations		() const;
	IC		void					special_danger_move		(const bool &value);

public:
	IC		CStalkerAnimationPair	&global					();
	IC		CStalkerAnimationPair	&head					();
	IC		CStalkerAnimationPair	&torso					();
	IC		CStalkerAnimationPair	&legs					();
	IC		CStalkerAnimationPair	&script					();
	IC		CAI_Stalker				&object					() const;
	IC		const float				&target_speed			() const;
	IC		const bool				&special_danger_move	() const;

#ifdef DEBUG
private:
			void					add_animation_stats		(const ANIMATION_ID &animation_id, const BLEND_ID *blend_id, bool just_started);
public:
			void					add_animation_stats		();
#endif // DEBUG

public:
	IC		AnimationSelector const	&global_selector		() const;
	IC		void					global_selector			(AnimationSelector const &selector);
	IC		AnimationCallback const	&global_callback		() const;
	IC		void					global_callback			(AnimationCallback const &callback);
	IC		AnimationModifier const	&global_modifier		() const;
	IC		void					global_modifier			(AnimationModifier const &modifier);
	IC		void					global_hand_usage		(bool value);
	IC		bool					hand_usage				() const;	// of whatever he plays now, a sign too
	IC	CStalkerAnimationData const &data_storage			() const;

public:
			void					remove_bone_callbacks		();
			void					assign_bone_callbacks		();
			void					update_barrel_lift			();
	IC		float					barrel_lift					() const;
};

#include "stalker_animation_manager_inline.h"
