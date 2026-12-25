////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_monsters_anims.h
//	Created 	: 23.05.2003
//  Modified 	: 23.05.2003
//	Author		: Serge Zhem
//	Description : Animation templates for all of the monsters
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "../../Include/xrRender/KinematicsAnimated.h"
#include "../ai_debug.h"

DEFINE_VECTOR	(MotionID,ANIM_VECTOR, ANIM_IT);

class CAniVector {
public:
	ANIM_VECTOR		A;

			void	Load	(IKinematicsAnimated *tpKinematics, LPCSTR caBaseName);
			void	Load	(IKinematicsAnimated *tpKinematics, LPCSTR caBaseName, LPCSTR caPreferredName);
};

template <LPCSTR caBaseNames[]> class CAniFVector {
public:
	ANIM_VECTOR		A;

	IC	void		Load(IKinematicsAnimated *tpKinematics, LPCSTR caBaseName)
	{
		A.clear			();
		string256		S;
		int j = 0;
		for (; caBaseNames[j]; ++j);
		A.resize		(j);
		for (int i=0; i<j; ++i) 
		{
			strconcat	(sizeof(S),S,caBaseName,caBaseNames[i]);
			A[i]		= tpKinematics->ID_Cycle_Safe(S);
#ifdef DEBUG
			if (A[i] && psAI_Flags.test(aiAnimation))
				Msg		("* Loaded animation %s",S);
#endif
		}
	}

	// the motions of the other name where they are, the order is the same
	IC	void		Load(IKinematicsAnimated *tpKinematics, LPCSTR caBaseName, LPCSTR caPreferredName)
	{
		Load			(tpKinematics,caBaseName);
		string256		S;
		for (int i=0, n=(int)A.size(); i<n; ++i)
		{
			MotionID const	motion = tpKinematics->ID_Cycle_Safe(strconcat(sizeof(S),S,caPreferredName,caBaseNames[i]));
			if (motion.valid())
				A[i]	= motion;
		}
	}
};

template <class TYPE_NAME, LPCSTR caBaseNames[]> class CAniCollection {
public:
	xr_vector<TYPE_NAME>	A;

	IC	void		Load(IKinematicsAnimated *tpKinematics, LPCSTR caBaseName)
	{
		A.clear		();
		string256	S;
		int j = 0;
		for (; caBaseNames[j]; ++j);
		A.resize	(j);
		for (int i=0; i<j; ++i)
			A[i].Load	(tpKinematics,strconcat(sizeof(S),S,caBaseName,caBaseNames[i]));
	}

	IC	void		Load(IKinematicsAnimated *tpKinematics, LPCSTR caBaseName, LPCSTR caPreferredName)
	{
		A.clear		();
		string256	S,P;
		int j = 0;
		for (; caBaseNames[j]; ++j);
		A.resize	(j);
		for (int i=0; i<j; ++i)
			A[i].Load	(tpKinematics,strconcat(sizeof(S),S,caBaseName,caBaseNames[i]),strconcat(sizeof(P),P,caPreferredName,caBaseNames[i]));
	}
};