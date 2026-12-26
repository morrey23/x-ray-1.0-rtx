#pragma once

#define TEMPLATE_SPECIALIZATION template <\
	typename _Object\
>

#define CStateBloodsuckerVampireApproachAbstract CStateBloodsuckerVampireApproach<_Object>

#define VAMPIRE_REACH_TIME		15000

TEMPLATE_SPECIALIZATION
CStateBloodsuckerVampireApproachAbstract::CStateBloodsuckerVampireApproach(_Object *obj) : inherited(obj)
{
}

TEMPLATE_SPECIALIZATION
CStateBloodsuckerVampireApproachAbstract::~CStateBloodsuckerVampireApproach()
{
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireApproachAbstract::initialize()
{
	inherited::initialize();
	object->path().prepare_builder	();	
}

TEMPLATE_SPECIALIZATION
void CStateBloodsuckerVampireApproachAbstract::execute()
{
	// установка параметров функциональных блоков
	object->set_action								(ACT_RUN);
	object->anim().accel_activate					(eAT_Aggressive);
	object->anim().accel_set_braking				(false);
	object->path().set_target_point					(object->EnemyMan.get_enemy()->Position(), object->EnemyMan.get_enemy()->ai_location().level_vertex_id());
	object->path().set_rebuild_time					(object->get_attack_rebuild_time());
	object->path().set_use_covers					(false);
	object->path().set_distance_to_end				(0.1f);
	object->path().set_use_dest_orient				(false);
	object->set_state_sound							(MonsterSound::eMonsterSoundAggressive);
}

TEMPLATE_SPECIALIZATION
bool CStateBloodsuckerVampireApproachAbstract::check_completion()
{
	return (time_state_started + VAMPIRE_REACH_TIME < Device.dwTimeGlobal);
}

