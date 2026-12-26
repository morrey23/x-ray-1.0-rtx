////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker_space.h
//	Created 	: 28.03.2003
//  Modified 	: 28.03.2003
//	Author		: Dmitriy Iassenev
//	Description : Stalker types and structures
////////////////////////////////////////////////////////////////////////////

#pragma once

#define	MAX_HEAD_TURN_ANGLE				(1.f*PI_DIV_4)

class CAI_Stalker; // PROBE
void PROBE_last_stand(CAI_Stalker &stalker, LPCSTR what); // PROBE

namespace StalkerSpace {
	enum EWoundStage {
		eWoundStageNone = u32(0),
		eWoundStageLight,		// he walks slowly and does not run
		eWoundStageHeavy,		// he hardly stands
		eWoundStageDown,		// he lies, see CAI_Stalker::wounded
	};

	enum EStalkerSounds {
		eStalkerSoundDie = u32(0),
		eStalkerSoundDieInAnomaly,
		eStalkerSoundInjuring,
		eStalkerSoundHumming,
		eStalkerSoundAlarm,
		eStalkerSoundAttackNoAllies,
		eStalkerSoundAttackAlliesSingleEnemy,
		eStalkerSoundAttackAlliesSeveralEnemies,
		eStalkerSoundBackup, 
		eStalkerSoundDetour,
		eStalkerSoundSearch1WithAllies,
		eStalkerSoundSearch1NoAllies,
		eStalkerSoundEnemyLostNoAllies,
		eStalkerSoundEnemyLostWithAllies,
		eStalkerSoundInjuringByFriend,
		eStalkerSoundPanicHuman,
		eStalkerSoundPanicMonster,
		eStalkerSoundTolls,
		eStalkerSoundWounded,
		eStalkerSoundGrenadeAlarm,
		eStalkerSoundFriendlyGrenadeAlarm,
		eStalkerSoundNeedBackup,
		eStalkerSoundRunningInDanger,
//		eStalkerSoundWalkingInDanger,
		eStalkerSoundKillWounded,
		eStalkerSoundHelpWounded,
		eStalkerSoundThanks,
		eStalkerSoundEnemyCriticallyWounded,
		eStalkerSoundEnemyKilledOrWounded,
		eStalkerSoundThrowGrenade,
		eStalkerSoundPostCombat,

		eStalkerSoundScript,
		eStalkerSoundDummy = u32(-1),
	};

	enum EStalkerSoundMasks {
		eStalkerSoundMaskAnySound					= u32(0),
		eStalkerSoundMaskDie						= u32(-1),
		eStalkerSoundMaskDieInAnomaly				= u32(-1),
		eStalkerSoundMaskInjuring					= u32(-1),
		eStalkerSoundMaskInjuringByFriend			= u32(-1),
		eStalkerSoundMaskNonTriggered				= u32(1 << 31) | (1 << 30),
		eStalkerSoundMaskNoHumming					= (1 << 29),
		eStalkerSoundMaskFree						= eStalkerSoundMaskNoHumming | eStalkerSoundMaskNonTriggered,
		eStalkerSoundMaskHumming					= 1 | eStalkerSoundMaskFree,
		eStalkerSoundMaskNoDanger					= (1 << 28),
		eStalkerSoundMaskDanger						= eStalkerSoundMaskNoDanger | eStalkerSoundMaskNonTriggered,
		eStalkerSoundMaskAlarm						= (1 <<  0) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskAttackNoAllies				= (1 <<  1) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskAttackAlliesSingleEnemy	= (1 <<  2) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskAttackAlliesSeveralEnemies	= (1 <<  3) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskBackup						= (1 <<  4) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskDetour						= (1 <<  5) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskSearch1NoAllies			= (1 <<  6) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskSearch1WithAllies			= (1 <<  7) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskEnemyLostNoAllies			= (1 <<  8) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskEnemyLostWithAllies		= (1 <<  9) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskNeedBackup					= (1 << 10) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskMovingInDanger				= (1 << 11) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskKillWounded				= (1 << 12) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskEnemyCriticallyWounded		= (1 << 13) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskEnemyKilledOrWounded		= (1 << 14) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskThrowGrenade				= (1 << 15) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskPostCombat					= (1 << 16) | eStalkerSoundMaskDanger,
		eStalkerSoundMaskPanicHuman					= eStalkerSoundMaskDanger,
		eStalkerSoundMaskPanicMonster				= eStalkerSoundMaskDanger,
		eStalkerSoundMaskTolls						= eStalkerSoundMaskDanger,
		eStalkerSoundMaskWounded					= eStalkerSoundMaskDanger,
		eStalkerSoundMaskGrenadeAlarm				= eStalkerSoundMaskDanger,
		eStalkerSoundMaskFriendlyGrenadeAlarm		= eStalkerSoundMaskDanger,
		eStalkerSoundMaskDummy						= u32(-1),
	};

	enum EFright {							// what has frightened him
		eFrightDeath = u32(0),				// a comrade has been killed beside him
		eFrightWound,						// badly wounded
		eFrightBullet,						// a burst has passed near him and he does not know where from
		eFrightGrenade,
		eFrightMonster,						// a beast that is too strong for him has appeared
	};

	enum EGrenadeMistake {					// of the one before whom a grenade falls, how often he makes them is in game_relations.ltx, grenade_..._k
		eGrenadeMistakeMiss = u32(0),		// does not notice it
		eGrenadeMistakeFreeze,				// stands and looks at it
		eGrenadeMistakeDuck,				// squats where he is and covers his head
		eGrenadeMistakeStray,				// runs where nothing hides him, or to his comrades
		eGrenadeMistakeReturn,				// decides too soon that it is over and comes back
		eGrenadeMistakeNone,
	};

	enum EStance {							// against his enemies, by their danger for him, see CAI_Stalker::enemy_danger
		eStanceHold = u32(0),				// lets them come and fires
		eStanceAttack,						// comes near himself, round a beast
		eStanceWithdraw,					// they are too strong : he backs away and fires, to his own people and to a wall
		eStanceFlee,						// runs, turns round from time to time and fires
	};

	enum EHand {
		eHandLeft = u32(0),
		eHandRight,
		eHandCount,
	};

	enum EMeleeAnimation {
		eMeleeAnimationBlow	= u32(0),
		eMeleeAnimationRecover,				// after the blow
		eMeleeAnimationShove,
	};

	enum ELine {
		eLineBack			= u32(0),		// behind the others, never the first
		eLineMiddle,
		eLineFront,							// goes first and round the enemy
	};

	// Where a man fights with a weapon of a class : the distances are parts of the reach of the weapon itself, see CWeapon::GetReach
	struct SRangeStyle {
		LPCSTR		m_name;
		float		m_min;
		float		m_best;
		float		m_max;
		float		m_hip_factor;			// of the spread on the run and from the hip
		ELine		m_line;					// of the squad
		bool		m_comes_closer;			// to an enemy who is farther than the maximum
		bool		m_keeps_away;			// leaves when the enemy comes nearer than the minimum
		bool		m_has_bursts;			// that cover the others
	};

	// the same of a man at this moment, metres
	struct SRange {
		float		m_min;
		float		m_best;
		float		m_max;
	};

	// how a launcher is used, every kind has a style of its own
	struct SLaunchStyle {
		float		m_max_distance;			// farther he does not try, whatever the grenade can
		float		m_miss;					// of a man of the middle rank
		float		m_aim_time;				// the same, milliseconds
		float		m_interval;				// the same, between two launches
		u32			m_max_count;			// one after another
		bool		m_arc;					// over his cover, a rocket flies straight
	};

	// of the one who steals up to an enemy, the more experienced, the better, see CAI_Stalker::stealth_style
	struct SStealthStyle {
		float		m_step_volume;			// for the ears of everybody, a part of the usual one
		float		m_speed;				// beside the enemy, the same
		float		m_watch_angle;			// so far from him the enemy looks when he feels that he is watched
		float		m_freeze_time;			// he does not stir so long after that, milliseconds, below zero he does not stop at all
		float		m_patience;				// but goes on after so long in any case, the same
		float		m_light_value;			// so many metres round a lit place he goes
		float		m_drop_back;			// the probability that he goes back into the dark when he has been noticed, and does not fire
		float		m_hide_time;			// so long he sits there before he comes again, milliseconds
	};

	enum EBodyAction {
		eBodyActionNone		= u32(0),
		eBodyActionHello,
		eBodyActionDummy	= u32(-1),
	};
};
