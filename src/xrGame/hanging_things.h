#pragma once

class IKinematics;
class CPhysicsShell;
struct SHit;

// Loads that hang on a rope : cranes, projectors. The rope is torn by a bullet, a knife or a blast, and the load comes down upon whoever is under it.
// [hanging_things] of system.ltx : the model = the bone that is fixed, the bone where the rope is torn
namespace hanging_things {

// 0 if nothing hangs in this model
LPCSTR					get_fixed_bones	(LPCSTR visual);

// before the shell is built : the joint may be torn, but not by the weight
void					prepare			(IKinematics& skeleton, LPCSTR visual);

// if it has met the rope and not the load
void					tear			(CPhysicsShell& shell, IKinematics& skeleton, LPCSTR visual, const SHit& hit);

}	// namespace hanging_things
