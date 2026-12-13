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

#include "trigger_teleport.h"

LINK_ENTITY_TO_CLASS( trigger_teleport, CTriggerTeleport );
LINK_ENTITY_TO_CLASS( info_teleport_destination, CPointEntity );

BEGIN_DATADESC( CTriggerTeleport )
	DEFINE_FUNCTION( TeleportTouch ),
	DEFINE_FUNCTION( DelayedTeleportThink ),
	DEFINE_FIELD( m_flDelay, FIELD_FLOAT ),
	DEFINE_FIELD( m_hDelayedToucher, FIELD_EHANDLE ),
END_DATADESC()

void CTriggerTeleport :: Spawn( void )
{
	InitTrigger();
	SetTouch( &CTriggerTeleport::TeleportTouch );
}

// RTN: "Delay before trigger" existe no FGD (base(Trigger), mesmo campo que
// aparece em qualquer trigger) mas nunca foi lido por este entity - so
// CBaseDelay tem "delay" de verdade (server/subs.cpp), e CBaseTrigger/
// CBaseToggle nao herdam dai. O teleporte sempre acontecia na hora exata do
// toque, ignorando o valor digitado no editor em silencio (fHandled=FALSE no
// CBaseEntity::KeyValue() generico). Mesmo padrao de KeyValue() explicito
// usado em CConveyorSetSpeed/CWeaponScripted.
void CTriggerTeleport :: KeyValue( KeyValueData *pkvd )
{
	if( FStrEq( pkvd->szKeyName, "delay" ))
	{
		m_flDelay = Q_atof( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else
		BaseClass::KeyValue( pkvd );
}

// Mesma logica de CBaseTrigger::TeleportTouch (server/triggers.cpp), so que
// com o teleporte de verdade adiado por m_flDelay quando > 0. So guarda UM
// toucher pendente por vez - um segundo toque enquanto ja ha um pendente e
// ignorado (o primeiro ainda vai completar).
void CTriggerTeleport :: TeleportTouch( CBaseEntity *pOther )
{
	if( !CanTouch( pOther )) return;
	if( IsLockedByMaster( pOther )) return;

	if( m_flDelay <= 0.0f )
	{
		CBaseTrigger::TeleportTouch( pOther );
		return;
	}

	if( m_hDelayedToucher != NULL )
		return; // ja tem um teleporte pendente - nao empilha outro

	m_hDelayedToucher = pOther;
	SetThink( &CTriggerTeleport::DelayedTeleportThink );
	SetNextThink( m_flDelay );
}

void CTriggerTeleport :: DelayedTeleportThink( void )
{
	CBaseEntity *pOther = m_hDelayedToucher;
	m_hDelayedToucher = NULL;
	SetThink( NULL );

	// o toucher pode ter morrido/sumido durante a espera (ex: jogador caiu e
	// foi removido, HVR reciclado) - CBaseTrigger::TeleportTouch nao checa
	// isso porque la o toque e sincrono, mas aqui atravessamos frames.
	if( !pOther ) return;

	CBaseTrigger::TeleportTouch( pOther );
}
