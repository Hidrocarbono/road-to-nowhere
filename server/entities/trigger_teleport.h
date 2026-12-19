/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
***/

#pragma once
#include "triggers.h"

class CTriggerTeleport : public CBaseTrigger
{
	DECLARE_CLASS( CTriggerTeleport, CBaseTrigger );
	DECLARE_DATADESC();
public:
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
private:
	// RTN: "Delay before trigger" aparece no FGD (base(Trigger)) mas o
	// CBaseTrigger/CBaseToggle nunca leu esse campo - so CBaseDelay tem
	// "delay" de verdade, e trigger_teleport nao herda dai. Sem isto o
	// teleporte sempre acontecia na hora do toque, ignorando o valor
	// digitado no editor em silencio. Guarda o toucher e adia o
	// teleporte de verdade via Think() quando m_flDelay > 0.
	void TeleportTouch( CBaseEntity *pOther );
	void EXPORT DelayedTeleportThink( void );

	float m_flDelay;
	EHANDLE m_hDelayedToucher;
};
