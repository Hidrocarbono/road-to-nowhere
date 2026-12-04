//=======================================================================
//			Copyright (C) Shambler Team 2005
//			r_view.cpp - multipass renderer
//=======================================================================

#include "hud.h"
#include "utils.h"
#include "r_view.h"
#include "ref_params.h"
#include "pm_movevars.h"
#include "pm_defs.h"
#include "gl_local.h"
#include "rtn_crosshair_state.h"	// RTN: RTN_IsCurrentSpreadIronSight() - ver o lean roll mais abaixo
#include "r_studioint.h"
#include "gl_studio.h"
#include "gl_cvars.h"
#include <mathlib.h>

// thirdperson camera
void CAM_Think( void ) {}
extern "C" {
	void DLLEXPORT CL_CameraOffset(float *ofs) { g_vecZero.CopyToArray(ofs); }
	int DLLEXPORT CL_IsThirdPerson(void) { return (gHUD.m_iCameraMode ? 1 : 0); }
}

cl_entity_t *v_intermission_spot;
float v_idlescale;
static bool is_paused = false;

// RTN Fase 5: lean smoothing state (shared between camera & viewmodel)
static float g_flLeanRoll = 0.0f;
static float g_flLeanOffset = 0.0f;

// RTN F10: modo PERNAS - true quando o viewent carrega o corpo do jogador
// (olhando para baixo). O renderer (gl_studio_draw.cpp) NAO re-sobrescreve
// o modelo com o viewmodel da arma enquanto esta flag estiver ligada.
bool g_bRTNLegs = false;

// RTN: 0..1, quanto a arma esta "mirada" agora (0 = quadril, 1 = mira total).
// Escrito por CMP5WeaponContext::WeaponIdle() (game_shared/weapons/mp5.cpp) -
// reusa o MESMO t do lerp de FOV, entao a arma sobe em sincronia com o zoom,
// nao num tempo separado. Lido aqui so no client (r_view.cpp so existe na
// dll do cliente); o servidor nunca toca nisto.
float g_flIronSightRaise = 0.0f;

cvar_t	*cl_bobcycle;
cvar_t	*cl_bob;
cvar_t	*cl_bobup;
cvar_t	*cl_waterdist;
cvar_t	*cl_chasedist;
cvar_t	*cl_weaponlag;
cvar_t	*cl_vsmoothing;
cvar_t	*cl_ironsight_raise;	// RTN: sobe o viewmodel na mira p/ alinhar com o tracante
// RTN: pose de SPRINT da arma (100% cliente, nao depende do modelo). Valores
// globais; unidades de mundo e graus. Sinais: yaw + = esquerda (mesma convencao
// do hack antigo), pitch + = cano para baixo. Se algum eixo sair invertido em
// jogo, basta inverter o sinal do cvar - nao precisa recompilar.
cvar_t	*rtn_sprint;			// 1 liga / 0 desliga
cvar_t	*rtn_sprint_minspeed;		// velocidade 2D minima p/ contar como sprint
cvar_t	*rtn_sprint_down;		// quanto a arma desce (unidades)
cvar_t	*rtn_sprint_side;		// amplitude do balanco lateral (unidades)
cvar_t	*rtn_sprint_pitch;		// pose: pitch (graus)
cvar_t	*rtn_sprint_yaw;		// pose: yaw (graus)
cvar_t	*rtn_sprint_roll;		// pose: roll (graus)
cvar_t	*rtn_sprint_sway;		// balanco ciclico: amplitude angular (graus)
cvar_t	*rtn_sprint_freq;		// ciclos/s a 320 u/s
cvar_t	*rtn_sprint_in;			// tempo de entrada (s)
cvar_t	*rtn_sprint_out;		// tempo de saida (s)
cvar_t	*rtn_sprint_resume;		// atraso p/ voltar ao sprint apos atirar/recarregar (s)
cvar_t	*rtn_lean_roll;			// RTN: roll da camera no lean (graus, so visual)
cvar_t	*v_centermove;
cvar_t	*v_centerspeed;
cvar_t	*cl_viewsize;

cvar_t	v_iyaw_cycle	= { "v_iyaw_cycle", "2", 0, 2 };
cvar_t	v_iroll_cycle	= { "v_iroll_cycle", "0.5", 0, 0.5 };
cvar_t	v_ipitch_cycle	= { "v_ipitch_cycle", "1", 0, 1 };
cvar_t	v_iyaw_level  	= { "v_iyaw_level", "0.3", 0, 0.3 };
cvar_t	v_iroll_level 	= { "v_iroll_level", "0.1", 0, 0.1 };
cvar_t	v_ipitch_level	= { "v_ipitch_level", "0.3", 0, 0.3 };

//============================================================================== 
//				VIEW RENDERING 
//============================================================================== 

//==========================
// V_ThirdPerson
//
// switch to third person
//==========================
void V_ThirdPerson( void )
{
	gHUD.m_iCameraMode = 1;
}

//==========================
// V_FirstPerson
//
// switch to first person
//==========================
void V_FirstPerson( void )
{
	gHUD.m_iCameraMode = 0;
}

//==========================
// V_Init
//==========================
void V_Init( void )
{
	v_centermove	= CVAR_REGISTER( "v_centermove", "0.15", 0 );
	v_centerspeed	= CVAR_REGISTER( "v_centerspeed","500", 0 );

	cl_bobcycle	= CVAR_REGISTER( "cl_bobcycle","0.8", 0 );
	cl_bob		= CVAR_REGISTER( "cl_bob","0.01", 0 );
	cl_bobup		= CVAR_REGISTER( "cl_bobup","0.5", 0 );
	cl_waterdist	= CVAR_REGISTER( "cl_waterdist","4", 0 );
	cl_chasedist	= CVAR_REGISTER( "cl_chasedist","112", 0 );
	cl_weaponlag	= CVAR_REGISTER( "cl_weaponlag", "0.3", FCVAR_ARCHIVE );
	cl_vsmoothing = CVAR_REGISTER("cl_vsmoothing", "0.05", FCVAR_ARCHIVE);
	// RTN: unidades de mundo para subir o viewmodel quando 100% mirado (0 =
	// desligado). O bullet SEMPRE sai da camera (GetGunPosition() = eye +
	// view_ofs, em CServerWeaponLayerImpl/CClientWeaponLayerImpl - nao muda
	// com a mira), entao o tiro ja vai onde a crosshair aponta; o que pode
	// nao bater e a mira DESENHADA no modelo da arma, que nao tem dado
	// nenhum de "onde fica o alho de mira" - so os attachments do cano
	// (usados pro flash/tracante). Ajuste este cvar OLHANDO A TELA em vez
	// de adivinhar um numero: mire numa superficie lisa a media distancia,
	// atire e compare o furo com onde a mira do modelo aponta.
	cl_ironsight_raise = CVAR_REGISTER( "cl_ironsight_raise", "1.5", FCVAR_ARCHIVE );
	cl_viewsize = CVAR_GET_POINTER("viewsize");

	rtn_lean_roll		= CVAR_REGISTER( "rtn_lean_roll", "12", FCVAR_ARCHIVE );
	rtn_sprint		= CVAR_REGISTER( "rtn_sprint", "1", FCVAR_ARCHIVE );
	rtn_sprint_minspeed	= CVAR_REGISTER( "rtn_sprint_minspeed", "210", FCVAR_ARCHIVE );
	rtn_sprint_down		= CVAR_REGISTER( "rtn_sprint_down", "3.0", FCVAR_ARCHIVE );
	rtn_sprint_side		= CVAR_REGISTER( "rtn_sprint_side", "1.5", FCVAR_ARCHIVE );
	rtn_sprint_pitch	= CVAR_REGISTER( "rtn_sprint_pitch", "14", FCVAR_ARCHIVE );
	rtn_sprint_yaw		= CVAR_REGISTER( "rtn_sprint_yaw", "12", FCVAR_ARCHIVE );
	rtn_sprint_roll		= CVAR_REGISTER( "rtn_sprint_roll", "8", FCVAR_ARCHIVE );
	rtn_sprint_sway		= CVAR_REGISTER( "rtn_sprint_sway", "4", FCVAR_ARCHIVE );
	rtn_sprint_freq		= CVAR_REGISTER( "rtn_sprint_freq", "1.8", FCVAR_ARCHIVE );
	rtn_sprint_in		= CVAR_REGISTER( "rtn_sprint_in", "0.22", FCVAR_ARCHIVE );
	rtn_sprint_out		= CVAR_REGISTER( "rtn_sprint_out", "0.30", FCVAR_ARCHIVE );
	rtn_sprint_resume	= CVAR_REGISTER( "rtn_sprint_resume", "0.5", FCVAR_ARCHIVE );

	R_InitializeConVars();
	ADD_COMMAND( "thirdperson", V_ThirdPerson );
	ADD_COMMAND( "firstperson", V_FirstPerson );
	ADD_COMMAND( "centerview", V_StartPitchDrift );
}

//==========================
// V_CalcBob
//
// Quakeworld bob code, this fixes jitters in the mutliplayer
// since the clock (pparams->time) isn't quite linear
//==========================
float V_CalcBob( struct ref_params_s *pparams )
{
	static double bobtime;
	static float bob, lasttime;
	float cycle;
	Vector vel;

	if( pparams->onground == -1 || pparams->time == lasttime )
		return bob;	

	lasttime = pparams->time;

	bobtime += pparams->frametime;
	cycle = bobtime - (int)( bobtime / cl_bobcycle->value ) * cl_bobcycle->value;
	cycle /= cl_bobcycle->value;
	
	if( cycle < cl_bobup->value )
	{
		cycle = M_PI * cycle / cl_bobup->value;
	}
	else
	{
		cycle = M_PI + M_PI * ( cycle - cl_bobup->value ) / ( 1.0f - cl_bobup->value );
	}

	vel = pparams->simvel;
	bob = sqrt( vel.x * vel.x + vel.y * vel.y ) * cl_bob->value;
	bob = bob * 0.3f + bob * 0.7f * sin( cycle );

	// RTN: extra weapon sway while running (Shift)
	if( pparams->cmd && ( pparams->cmd->buttons & IN_RUN ))
		bob *= 1.4f;

	return bound( -7, bob, 4 );
}

extern cvar_t *cl_forwardspeed;

static struct
{
	float	pitchvel;
	int  	nodrift;
	float	driftmove;
	double	laststop;
} pd;

//==========================
// V_StartPitchDrift
//==========================
void V_StartPitchDrift( void )
{
	if( pd.laststop == GET_CLIENT_TIME( ))
	{
		// something else is keeping it from drifting
		return;
	}

	if( pd.nodrift || !pd.pitchvel )
	{
		pd.pitchvel = v_centerspeed->value;
		pd.driftmove = 0;
		pd.nodrift = 0;
	}
}

//==========================
// V_StopPitchDrift
//==========================
void V_StopPitchDrift( void )
{
	pd.laststop = GET_CLIENT_TIME();
	pd.nodrift = 1;
	pd.pitchvel = 0;
}

/*
===============
V_DriftPitch

Moves the client pitch angle towards idealpitch sent by the server.

If the user is adjusting pitch manually, either with lookup/lookdown,
mlook and mouse, or klook and keyboard, pitch drifting is constantly stopped.
===============
*/
void V_DriftPitch( struct ref_params_s *pparams )
{
	if( gEngfuncs.IsNoClipping() || !pparams->onground || pparams->demoplayback )
	{
		pd.driftmove = 0;
		pd.pitchvel = 0;
		return;
	}

	if( pd.nodrift )
	{
		if( fabs( pparams->cmd->forwardmove ) < cl_forwardspeed->value )
		{
			pd.driftmove = 0;
		}
		else
		{
			pd.driftmove += pparams->frametime;
		}

		if( pd.driftmove > v_centermove->value )
			V_StartPitchDrift ();
		return;
	}
	
	float delta = pparams->idealpitch - pparams->cl_viewangles[PITCH];

	if( !delta )
	{
		pd.pitchvel = 0;
		return;
	}

	float move = pparams->frametime * pd.pitchvel;
	pd.pitchvel += pparams->frametime * v_centerspeed->value;
	
	if( delta > 0 )
	{
		if( move > delta )
		{
			pd.pitchvel = 0;
			move = delta;
		}

		pparams->cl_viewangles[PITCH] += move;
	}
	else if( delta < 0 )
	{
		if( move > -delta )
		{
			pd.pitchvel = 0;
			move = -delta;
		}

		pparams->cl_viewangles[PITCH] -= move;
	}
}

//==========================
// V_CalcGunAngle
//==========================
void V_CalcGunAngle( struct ref_params_s *pparams )
{	
	cl_entity_t *viewent;
	
	g_bRTNLegs = false;  // RTN F10: so fica ativo se o corpo for aplicado abaixo

	viewent = GET_VIEWMODEL();
	if( !viewent ) return;

	// RTN: com a janela de documento aberta, o viewmodel some.
	//
	// A janela PAUSA o jogo (hud_textwindow.cpp), e com o jogo pausado o
	// viewmodel deixa de ser reposicionado - mas a camera ainda gira, porque o
	// jogador precisa do mouse para clicar no botao de fechar. O resultado era a
	// arma congelada no ultimo ponto, aparecendo "solta no mundo" ao girar a
	// vista, como se fosse uma camera livre.
	//
	// Esconder e mais honesto que tentar manter o alinhamento: durante a leitura
	// do documento a arma nao tem por que estar na tela.
	if( gHUD.m_TextWindow.IsOpen( ))
	{
		viewent->model = NULL;
		viewent->curstate.modelindex = 0;
		return;
	}

	// RTN F10: PERNAS - olhando para BAIXO, troca o viewmodel pelo modelo do
	// jogador (as pernas, mecanismo classico do HL), independente da arma
	// equipada (so geometrico). O engine re-monta o viewent a cada frame
	// (cl_view.c:103), entao ao olhar para cima/frente a arma volta.
	// NOTA: usa o VETOR forward (pparams->forward[2] < -0.7 = ~45° p/ baixo)
	// em vez do pitch - imune a convencao de sinal (GoldSrc: pitch positivo =
	// baixo; mas o forward.z negativo e SEMPRE "olhando para o chao").
	// Usa models/player_legs.mdl (o modelo de PERNAS do P2 - 8 sequencias;
	// as SOMBRAS dinamicas continuam com o player.mdl completo, que e o
	// modelo real do jogador no mundo - o viewent nao gera sombra).
	if( pparams->forward[2] < -0.7f )
	{
		int iLegs = gEngfuncs.pEventAPI->EV_FindModelIndex( "models/player_legs.mdl" );
		if( iLegs > 0 )
		{
			viewent->model = IEngineStudio.GetModelByIndex( iLegs );
			viewent->curstate.modelindex = iLegs;
			// RTN F10 fix (pernas nao apareciam - so a sombra): o viewent
			// herda o estado do viewmodel da arma (renderamt 0 / EF_NODRAW
			// em alguns casos) - garante o desenho visivel do corpo
			viewent->curstate.renderamt = 255;
			viewent->curstate.effects &= ~EF_NODRAW;
			viewent->curstate.frame = 0;
			viewent->curstate.framerate = 1.0f;
			// animacao: usa a gaitsequence do jogador (caminhada/parado)
			cl_entity_t *pLocal = gEngfuncs.GetLocalPlayer();
			if( pLocal )
			{
				int iSeq = pLocal->curstate.gaitsequence;
				// RTN F10 fix: o player_legs.mdl tem as 8 seq em ORDEM
				// DIFERENTE do player.mdl (walk2handed=3/run2=4 invertidos
				// vs 4/3). Mapeia pelo LABEL da sequencia (robusto, nao
				// depende da ordem dos indices).
				studiohdr_t *pPlayerHdr = (studiohdr_t *)IEngineStudio.Mod_Extradata(
					IEngineStudio.GetModelByIndex( gEngfuncs.pEventAPI->EV_FindModelIndex( "models/player.mdl" )));
				studiohdr_t *pLegsHdr = (studiohdr_t *)IEngineStudio.Mod_Extradata( viewent->model );
				if( pPlayerHdr && pLegsHdr && iSeq >= 0 && iSeq < pPlayerHdr->numseq )
				{
					mstudioseqdesc_t *pSrc = (mstudioseqdesc_t *)((byte *)pPlayerHdr + pPlayerHdr->seqindex) + iSeq;
					int iMatch = -1;
					for( int i = 0; i < pLegsHdr->numseq; i++ )
					{
						mstudioseqdesc_t *pDst = (mstudioseqdesc_t *)((byte *)pLegsHdr + pLegsHdr->seqindex) + i;
						if( !Q_strncmp( pSrc->label, pDst->label, 32 ))
						{
							iMatch = i;
							break;
						}
					}
					if( iMatch >= 0 ) iSeq = iMatch;
				}
				viewent->curstate.sequence = iSeq;
				viewent->curstate.animtime = pparams->time;
			}
			// RTN F10 fix (user): corpo em PE - o viewent herda o pitch da
			// camera (olhar p/ baixo = corpo "deita" na horizontal). O corpo
			// real nao inclina com o olhar; so o yaw (direcao) acompanha.
			viewent->angles[PITCH] = 0.0f;
			g_bRTNLegs = true;  // RTN F10: renderer nao troca o modelo pela arma
			return;  // pernas nao recebem o bob/roll da arma
		}
		// RTN F10 fix (bug da fumaca): o return ANTIGO ficava FORA do if -
		// ao olhar para o chao sem o modelo das pernas, o viewent ficava com
		// o modelo da arma + a animacao pendurada -> o evento 5001 do QC
		// disparava a fumaca/muzzle sem atirar. Agora: sem o modelo, o
		// viewmodel normal continua (sem o evento espurio).
	}

	// RTN fix: pparams->crosshairangle e nativo do engine (auto-mira/suavizacao
	// classica do GoldSrc) - soma um offset ao angulo do MODELO da arma (yaw
	// 100%, pitch 25%) sem o mesmo offset existir na camera real. Fora da
	// mira isso da uma sensacao de peso/vida a arma (mantido de proposito -
	// pedido do user). Mirado, vira o MESMO problema de fundo do roll do
	// lean e do tracante (ja corrigidos): o modelo da arma diverge
	// visualmente do centro real da tela conforme o jogador olha ao redor,
	// mesmo o tiro real saindo sempre do centro (GetCameraOrientation() nunca
	// usou crosshairangle). RTN_IsCurrentSpreadIronSight() e o mesmo sinal
	// local, recalculado todo frame, ja validado em jogo pro roll do lean -
	// ver o comentario grande em V_CalcViewRoll ou a secao de lean mais abaixo.
	bool bAimingNowGun = RTN_HasCurrentSpread() && RTN_IsCurrentSpreadIronSight();
	if( bAimingNowGun )
	{
		viewent->angles[YAW] = pparams->viewangles[YAW];
		viewent->angles[PITCH] = pparams->viewangles[PITCH];
	}
	else
	{
		viewent->angles[YAW] = pparams->viewangles[YAW] + pparams->crosshairangle[YAW];
		viewent->angles[PITCH] = pparams->viewangles[PITCH] + pparams->crosshairangle[PITCH] * 0.25f;
	}

	// (o antigo hack de +3.5 graus de yaw ao segurar IN_RUN foi substituido
	// pela pose completa de sprint - ver V_ApplySprintPose)

	viewent->angles[ROLL] -= v_idlescale * sin( pparams->time * v_iroll_cycle.value ) * v_iroll_level.value;
	
	// don't apply all of the v_ipitch to prevent normally unseen parts of viewmodel from coming into view.
	viewent->angles[PITCH] -= v_idlescale * sin( pparams->time*v_ipitch_cycle.value ) * (v_ipitch_level.value * 0.5f);
	viewent->angles[YAW] -= v_idlescale * sin( pparams->time*v_iyaw_cycle.value ) * v_iyaw_level.value;

	viewent->latched.prevangles = viewent->angles;
	viewent->curstate.angles = viewent->angles;
}

//==========================
// V_ApplySprintPose
//
// RTN: pose de corrida da arma, calculada toda no cliente (o modelo nao tem
// animacao de sprint). Tres fases:
//   entrada - a arma desce e gira (rtn_sprint_in, smoothstep)
//   ciclo   - balanco direita<->esquerda preso a velocidade (passos)
//   saida   - a arma sobe de volta ao normal (rtn_sprint_out, smoothstep)
// Atirar / recarregar / mirar CANCELA o sprint (o tiro funciona como sempre;
// nada de servidor ou predicao). Depois de atirar ou recarregar a pose espera
// rtn_sprint_resume s antes de voltar, pra arma nao "pular" no meio da recarga.
// Chamada DEPOIS do V_CalcViewModelLag: o lag suaviza movimento de mira, e
// aqui ele so amplificaria o balanco.
//==========================
static void V_ApplySprintPose( ref_params_t *pparams, Vector &origin, Vector &angles )
{
	static float s_flBlend = 0.0f;	// 0..1 (linear; suavizado no uso)
	static float s_flPhase = 0.0f;	// fase do ciclo (radianos)
	static float s_flHoldUntil = 0.0f;	// sprint suprimido ate este instante

	const float dt = pparams->frametime;
	if( dt <= 0.0f ) // pausado: congela
	{
		if( s_flBlend <= 0.0f ) return;
	}
	else
	{
		const int keys = gHUD.m_iKeyBits;

		// mapa novo zera pparams->time; nao fica preso numa supressao antiga
		if( s_flHoldUntil > pparams->time + rtn_sprint_resume->value )
			s_flHoldUntil = 0.0f;

		// atirar/recarregar cancela e segura o sprint por um tempo
		if( keys & ( IN_ATTACK | IN_ATTACK2 | IN_RELOAD ))
			s_flHoldUntil = pparams->time + rtn_sprint_resume->value;

		Vector vVel = pparams->simvel;	// mesmo padrao do V_CalcBob
		const float flSpeed = vVel.Length2D();

		bool bWant = rtn_sprint->value != 0.0f
			&& ( keys & IN_RUN ) && ( keys & IN_FORWARD )
			&& !( keys & ( IN_DUCK | IN_JUMP ))
			&& pparams->onground != -1
			&& flSpeed > rtn_sprint_minspeed->value
			&& gHUD.m_Status.GetStamina() >= 1.0f	// sem folego: a arma ja sobe
			&& g_flIronSightRaise < 0.05f		// mirando
			&& pparams->time >= s_flHoldUntil
			&& !g_bRTNLegs
			&& !CL_IsThirdPerson();

		if( bWant )
			s_flBlend += dt / Q_max( 0.01f, rtn_sprint_in->value );
		else
			s_flBlend -= dt / Q_max( 0.01f, rtn_sprint_out->value );
		s_flBlend = bound( 0.0f, s_flBlend, 1.0f );

		if( s_flBlend > 0.0f )
		{
			// ciclo preso a velocidade (a 320 u/s = rtn_sprint_freq passos/s)
			float flScale = bound( 0.5f, flSpeed / 320.0f, 1.3f );
			s_flPhase += dt * rtn_sprint_freq->value * flScale * ( 2.0f * M_PI );
			if( s_flPhase > 2.0f * M_PI ) s_flPhase -= 2.0f * M_PI;
		}
		else
		{
			s_flPhase = 0.0f; // proxima entrada comeca sempre do centro
		}
	}

	if( s_flBlend <= 0.0f ) return;

	// smoothstep: arranca e assenta suave, sem "tapa" nas pontas
	const float s = s_flBlend * s_flBlend * ( 3.0f - 2.0f * s_flBlend );

	const float flSin = sin( s_flPhase );
	const float flDip = 0.5f - 0.5f * cos( s_flPhase * 2.0f ); // 0..1, 2 batidas por ciclo

	// posicao: desce + balanco lateral (+ = direita) + leve afundada a cada passo
	origin -= pparams->up * ( rtn_sprint_down->value * s + flDip * 0.6f * s );
	origin += pparams->right * ( flSin * rtn_sprint_side->value * s );

	// rotacao: pose base + balanco angular. flSin > 0 empurra a arma para a
	// direita (yaw/roll do sway oposto ao da pose); < 0 para a esquerda.
	angles[PITCH] += rtn_sprint_pitch->value * s + flDip * 1.0f * s;
	angles[YAW]   += rtn_sprint_yaw->value * s - flSin * rtn_sprint_sway->value * s;
	angles[ROLL]  += rtn_sprint_roll->value * s - flSin * rtn_sprint_sway->value * 0.5f * s;
}

//==========================
// V_CalcViewModelLag
//==========================
void V_CalcViewModelLag( ref_params_t *pparams, Vector &origin, Vector &angles, const Vector &original_angles )
{
	static Vector m_vecLastFacing;
	Vector vOriginalOrigin = origin;
	Vector vOriginalAngles = angles;

	// Calculate our drift
	Vector forward, right, up;

	AngleVectors( angles, forward, right, up );

	if( pparams->frametime != 0.0f )	// not in paused
	{
		Vector vDifference;

		vDifference = forward - m_vecLastFacing;

		float flSpeed = 5.0f;

		// If we start to lag too far behind, we'll increase the "catch up" speed.
		// Solves the problem with fast cl_yawspeed, m_yaw or joysticks rotating quickly.
		// The old code would slam lastfacing with origin causing the viewmodel to pop to a new position
		float flDiff = vDifference.Length();

		if(( flDiff > cl_weaponlag->value ) && ( cl_weaponlag->value > 0.0f ))
		{
			float flScale = flDiff / cl_weaponlag->value;
			flSpeed *= flScale;
		}

		// FIXME:  Needs to be predictable?
		m_vecLastFacing = m_vecLastFacing + vDifference * ( flSpeed * pparams->frametime );
		// Make sure it doesn't grow out of control!!!
		m_vecLastFacing = m_vecLastFacing.Normalize();
		origin = origin + (vDifference * -1.0f) * flSpeed;
	}

	AngleVectors( original_angles, forward, right, up );

	float pitch = original_angles[PITCH];

	if( pitch > 180.0f )
	{
		pitch -= 360.0f;
	}
	else if( pitch < -180.0f )
	{
		pitch += 360.0f;
	}

	if( cl_weaponlag->value <= 0.0f )
	{
		origin = vOriginalOrigin;
		angles = vOriginalAngles;
	}
	else
	{
		// FIXME: These are the old settings that caused too many exposed polys on some models
		origin = origin + forward * ( -pitch * 0.035f );
		origin = origin + right * ( -pitch * 0.03f );
		origin = origin + up * ( -pitch * 0.02f );
	}
}

//==========================
// V_AddIdle
//==========================
void V_AddIdle( struct ref_params_s *pparams )
{
	pparams->viewangles[ROLL] += v_idlescale * sin(pparams->time*v_iroll_cycle.value) * v_iroll_level.value;
	pparams->viewangles[PITCH] += v_idlescale * sin(pparams->time*v_ipitch_cycle.value) * v_ipitch_level.value;
	pparams->viewangles[YAW] += v_idlescale * sin(pparams->time*v_iyaw_cycle.value) * v_iyaw_level.value;
}

//==========================
// V_CalcViewRoll
//==========================
void V_CalcViewRoll( struct ref_params_s *pparams )
{
	float   sign, side, value;
	Vector  right;
	
	cl_entity_t *viewentity = GET_ENTITY( pparams->viewentity );
	if( !viewentity ) return;

	AngleVectors( viewentity->angles, NULL, right, NULL );
	side = DotProduct( pparams->simvel, right );
	sign = side < 0 ? -1 : 1;
	side = fabs( side );
	value = pparams->movevars->rollangle;

	if( side < pparams->movevars->rollspeed )
		side = side * value / pparams->movevars->rollspeed;
	else side = value;

	side = side * sign;		
	pparams->viewangles[ROLL] += side;

	if( pparams->health <= 0 && ( pparams->viewheight[2] != 0 ))
	{
		// only roll the view if the player is dead and the viewheight[2] is nonzero 
		// this is so deadcam in multiplayer will work.
		pparams->viewangles[ROLL] = 80; // dead view angle
		return;
	}
}

//==========================
// V_CalcSendOrigin
//==========================
void V_CalcSendOrigin( struct ref_params_s *pparams )
{
	// never let view origin sit exactly on a node line, because a water plane can
	// dissapear when viewed with the eye exactly on it.
	// FIXME, we send origin at 1/128 now, change this?
	// the server protocol only specifies to 1/16 pixel, so add 1/32 in each axis
	pparams->vieworg[0] += 1.0f / 32;
	pparams->vieworg[1] += 1.0f / 32;
	pparams->vieworg[2] += 1.0f / 32;
}

//==========================
// V_GetChaseOrigin
//==========================
void V_GetChaseOrigin( const Vector &angles, const Vector &origin, float distance, Vector &returnvec )
{
	Vector vecStart, vecEnd;
	pmtrace_t *trace;
	int maxLoops = 8;

	Vector forward, right, up;	

	// trace back from the target using the player's view angles
	AngleVectors( angles, forward, right, up );
	forward = -forward;

	vecStart = origin;
	vecEnd = vecStart + forward * distance;

	int ignoreent = -1;	// first, ignore no entity
	cl_entity_t *ent = NULL;

	while( maxLoops > 0 )
	{
		trace = gEngfuncs.PM_TraceLine( vecStart, vecEnd, PM_TRACELINE_PHYSENTSONLY, 2, ignoreent );
		if( trace->ent <= 0 ) break; // we hit the world or nothing, stop trace

		ent = GET_ENTITY( PM_GetPhysEntInfo( trace->ent ));
		if( ent == NULL ) break;

		// hit non-player solid BSP, stop here
		if( ent->curstate.solid == SOLID_BSP && !ent->player )
			break;

		// if close enought to end pos, stop, otherwise continue trace
		if(( vecEnd - trace->endpos ).Length() < 1.0f )
		{
			break;
		}
		else
		{
			ignoreent = trace->ent;	// ignore last hit entity
			vecStart = trace->endpos;
		}
		maxLoops--;
	}  

	returnvec = trace->endpos + trace->plane.normal * 8;
}

// remaps an angular variable to a 3 band function:
// 0 <= t < start :		f(t) = 0
// start <= t <= end :	f(t) = end * spline(( t-start) / (end-start) )  // s curve between clamped and linear
// end < t :			f(t) = t
float RemapAngleRange( float startInterval, float endInterval, float value, RemapAngleRange_CurvePart_t *peCurvePart )
{
	// Fixup the roll
	value = AngleNormalize( value );
	float absAngle = fabs(value);

	// beneath cutoff?
	if( absAngle < startInterval )
	{
		if( peCurvePart )
		{
			*peCurvePart = RemapAngleRange_CurvePart_Zero;
		}
		value = 0;
	}
	// in spline range?
	else if( absAngle <= endInterval )
	{
		float newAngle = SimpleSpline(( absAngle - startInterval ) / ( endInterval-startInterval )) * endInterval;

		// grab the sign from the initial value
		if( value < 0 )
		{
			newAngle *= -1;
		}

		if( peCurvePart )
		{
			*peCurvePart = RemapAngleRange_CurvePart_Spline;
		}
		value = newAngle;
	}
	// else leave it alone, in linear range
	else if( peCurvePart )
	{
		*peCurvePart = RemapAngleRange_CurvePart_Linear;
	}

	return value;
}

float ApplyViewLocking( ref_params_t *params, float flAngleRaw, float flAngleClamped, ViewLockData_t &lockData, RemapAngleRange_CurvePart_t eCurvePart )
{
	// If we're set up to never lock this degree of freedom, return the clamped value.
	if( lockData.flLockInterval == 0 )
		return flAngleClamped;

	float flAngleOut = flAngleClamped;

	// Lock the view if we're in the linear part of the curve, and keep it locked
	// until some duration after we return to the flat (zero) part of the curve.
	if(( eCurvePart == RemapAngleRange_CurvePart_Linear ) || ( lockData.bLocked && ( eCurvePart == RemapAngleRange_CurvePart_Spline )))
	{
		lockData.bLocked = true;
		lockData.flUnlockTime = params->time + lockData.flLockInterval;
		flAngleOut = flAngleRaw;
	}
	else
	{
		if(( lockData.bLocked ) && ( params->time > lockData.flUnlockTime ))
		{
			lockData.bLocked = false;
			if ( lockData.flUnlockBlendInterval > 0 )
			{
				lockData.flUnlockTime = params->time;
			}
			else
			{
				lockData.flUnlockTime = 0;
			}
		}

		if ( !lockData.bLocked )
		{
			if( lockData.flUnlockTime != 0 )
			{
				// Blend out from the locked raw view (no remapping) to a remapped view.
				float flBlend = RemapValClamped( params->time-lockData.flUnlockTime, 0, lockData.flUnlockBlendInterval, 0, 1 );
				Msg( "BLEND %f\n", flBlend );

				flAngleOut = Lerp( flBlend, flAngleRaw, flAngleClamped );

				if( flBlend >= 1.0f )
				{
					lockData.flUnlockTime = 0;
				}
			}
			else
			{
				// Not blending out from a locked view to a remapped view.
				Msg( "CLAMPED\n" );
				flAngleOut = flAngleClamped;
			}
		}
		else
		{
			Msg( "STILL LOCKED\n" );
			flAngleOut = flAngleRaw;
		}
	}

	return flAngleOut;
}

void RemapViewAngles( struct ref_params_s *pparams, ViewSmoothingData_t *pData, Vector &vehicleEyeAngles )
{
	Vector vecEyeAnglesRemapped;

	// Clamp pitch.
	RemapAngleRange_CurvePart_t ePitchCurvePart;
	vecEyeAnglesRemapped.x = RemapAngleRange( pData->flPitchCurveZero, pData->flPitchCurveLinear, vehicleEyeAngles.x, &ePitchCurvePart );

	vehicleEyeAngles.z = vecEyeAnglesRemapped.z = AngleNormalize( vehicleEyeAngles.z );

	// Blend out the roll dampening as our pitch approaches 90 degrees, to avoid gimbal lock problems.
	float flBlendRoll = 1.0;

	if( fabs( vehicleEyeAngles.x ) > 60 )
	{
		flBlendRoll = RemapValClamped( fabs( vecEyeAnglesRemapped.x ), 60, 80, 1, 0);
	}

	RemapAngleRange_CurvePart_t eRollCurvePart;
	float flRollDamped = RemapAngleRange( pData->flRollCurveZero, pData->flRollCurveLinear, vecEyeAnglesRemapped.z, &eRollCurvePart );
	vecEyeAnglesRemapped.z = Lerp( flBlendRoll, vecEyeAnglesRemapped.z, flRollDamped );

	//Msg("PITCH ");
	vehicleEyeAngles.x = ApplyViewLocking( pparams, vehicleEyeAngles.x, vecEyeAnglesRemapped.x, pData->pitchLockData, ePitchCurvePart );

	//Msg("ROLL ");
	vehicleEyeAngles.z = ApplyViewLocking( pparams, vehicleEyeAngles.z, vecEyeAnglesRemapped.z, pData->rollLockData, eRollCurvePart );
}

//==========================
// V_CalcCameraRefdef
//==========================
void V_CalcCameraRefdef( struct ref_params_s *pparams )
{
	static float lasttime, oldz = 0;

	// get viewentity and monster eyeposition
	cl_entity_t *view = GET_ENTITY( pparams->viewentity );

 	if( view )
	{		 
		pparams->vieworg = view->origin;
		pparams->viewangles = view->angles;

		studiohdr_t *viewmonster = (studiohdr_t *)IEngineStudio.Mod_Extradata( view->model );

		if( viewmonster && view->curstate.eflags & EFLAG_SLERP )
		{
			Vector forward;
			AngleVectors( pparams->viewangles, forward, NULL, NULL );

			Vector viewpos = viewmonster->eyeposition;

			if( viewpos == g_vecZero )
				viewpos = Vector( 0, 0, 8 );	// monster_cockroach

			pparams->vieworg += viewpos + forward * 8;	// best value for humans
			// NOTE: fov computation moved into r_main.cpp
		}

		// this is smooth stair climbing in thirdperson mode but not affected for client model :(
		if( !pparams->smoothing && pparams->onground && view->origin[2] - oldz > 0.0f && viewmonster != NULL )
		{
			float steptime;
		
			steptime = pparams->time - lasttime;
			if( steptime < 0 ) steptime = 0;

			oldz += steptime * 150.0f;

			if( oldz > view->origin[2] )
				oldz = view->origin[2];
			if( view->origin[2] - oldz > pparams->movevars->stepsize )
				oldz = view->origin[2] - pparams->movevars->stepsize;

			pparams->vieworg[2] += oldz - view->origin[2];
		}
		else
		{
			oldz = view->origin[2];
		}

		lasttime = pparams->time;              	

		// g-cont. apply shake to camera
		gEngfuncs.V_CalcShake();
		gEngfuncs.V_ApplyShake( pparams->vieworg, pparams->viewangles, 1.0f );
	}
}

#define MAX_SPOTS	16

//==========================
// V_FindIntermisionSpot
//==========================
cl_entity_t *V_FindIntermisionSpot( struct ref_params_s *pparams )
{
	int i, j, spotindex[MAX_SPOTS];
	cl_entity_t *ent;

	// found intermission point
	for( i = 0, j = 0; i < pparams->max_entities; i++ )
	{
		ent = GET_ENTITY( i );

		if( ent && ent->curstate.eflags & EFLAG_INTERMISSION )
		{
			spotindex[j] = ent->index;
			if( ++j >= MAX_SPOTS ) break; // full
		}
	}	
	
	// ok, we have list of intermission spots
	if( j != 0 )
	{
		if( j > 1 ) j = RANDOM_LONG( 0, j );
		ent = GET_ENTITY( spotindex[j-1] );
	}
	else
	{
		// defaulted to player view
		ent = gEngfuncs.GetLocalPlayer();
	}	

	return ent;
}

//==========================
// V_CalcIntermisionRefdef
//==========================
void V_CalcIntermisionRefdef( struct ref_params_s *pparams )
{
          if( !v_intermission_spot )
          	v_intermission_spot = V_FindIntermisionSpot( pparams );

	pparams->vieworg = v_intermission_spot->origin;
	pparams->viewangles = v_intermission_spot->angles;

	cl_entity_t *view = GET_VIEWMODEL();	
	view->model = NULL;

	// allways idle in intermission
	float old = v_idlescale;
	v_idlescale = 1;
	V_AddIdle( pparams );
	v_idlescale = old;
}

//==========================
// V_CalcThirdPersonRefdef
//==========================
void V_CalcThirdPersonRefdef( struct ref_params_s * pparams )
{
	static float lasttime, oldz = 0;

	pparams->vieworg = pparams->simorg;
	pparams->vieworg += pparams->viewheight;
	pparams->viewangles = pparams->cl_viewangles;

	V_CalcSendOrigin( pparams );

	// this is smooth stair climbing in thirdperson mode but not affected for client model :(
	if( !pparams->smoothing && pparams->onground && pparams->simorg[2] - oldz > 0.0f )
	{
		float steptime;
		
		steptime = pparams->time - lasttime;
		if( steptime < 0 ) steptime = 0;

		oldz += steptime * 150.0f;

		if( oldz > pparams->simorg[2] )
			oldz = pparams->simorg[2];
		if( pparams->simorg[2] - oldz > pparams->movevars->stepsize )
			oldz = pparams->simorg[2] - pparams->movevars->stepsize;

		pparams->vieworg[2] += oldz - pparams->simorg[2];
	}
	else
	{
		oldz = pparams->simorg[2];
	}

	lasttime = pparams->time;

	V_GetChaseOrigin( pparams->viewangles, pparams->vieworg, cl_chasedist->value, pparams->vieworg );

	float pitch = pparams->viewangles[PITCH];

	// normalize angles
	if( pitch > 180.0f ) 
		pitch -= 360.0f;
	else if( pitch < -180.0f )
		pitch += 360.0f;

	// player pitch is inverted
	pitch /= -3.0;

	cl_entity_t *ent = GET_LOCAL_PLAYER();

	// slam local player's pitch value
	ent->angles[PITCH] = pitch;
	ent->curstate.angles[PITCH] = pitch;
	ent->prevstate.angles[PITCH] = pitch;
	ent->latched.prevangles[PITCH] = pitch;
}

//==========================
// V_CalcWaterLevel
//==========================
float V_CalcWaterLevel( struct ref_params_s *pparams )
{
	float waterOffset = 0.0f;
	
	if( pparams->waterlevel >= 2 )
	{
		int waterEntity = WATER_ENTITY( pparams->simorg );
		float waterDist = cl_waterdist->value;

		if( waterEntity >= 0 && waterEntity < pparams->max_entities )
		{
			cl_entity_t *pwater = GET_ENTITY( waterEntity );
			if( pwater && ( pwater->model != NULL ))
				waterDist += ( pwater->curstate.scale * 16.0f );
		}

		Vector point = pparams->vieworg;

		// eyes are above water, make sure we're above the waves
		if( pparams->waterlevel == 2 )	
		{
			point.z -= waterDist;

			for( int i = 0; i < waterDist; i++ )
			{
				int contents = POINT_CONTENTS( point );
				if( contents > CONTENTS_WATER )
					break;
				point.z += 1;
			}
			waterOffset = (point.z + waterDist) - pparams->vieworg[2];
		}
		else
		{
			// eyes are under water. Make sure we're far enough under
			point[2] += waterDist;

			for( int i = 0; i < waterDist; i++ )
			{
				int contents = POINT_CONTENTS( point );
				if( contents <= CONTENTS_WATER )
					break;

				point.z -= 1;
			}
			waterOffset = (point.z - waterDist) - pparams->vieworg[2];
		}
	}

	return waterOffset;
}

#define ORIGIN_BACKUP	64
#define ORIGIN_MASK		( ORIGIN_BACKUP - 1 )

typedef struct 
{
	Vector	Origins[ORIGIN_BACKUP];
	float	OriginTime[ORIGIN_BACKUP];

	Vector	Angles[ORIGIN_BACKUP];
	float	AngleTime[ORIGIN_BACKUP];

	int	CurrentOrigin;
	int	CurrentAngle;
} viewinterp_t;

//==========================
// V_InterpolatePos
//==========================
void V_InterpolatePos( struct ref_params_s *pparams )
{
	static Vector lastorg;
	static viewinterp_t	ViewInterp;

	// view is the weapon model (only visible from inside body )
	cl_entity_t *view = GET_VIEWMODEL();

	Vector delta = pparams->simorg - lastorg;

	if( delta.Length() != 0.0f )
	{
		ViewInterp.Origins[ViewInterp.CurrentOrigin & ORIGIN_MASK] = pparams->simorg;
		ViewInterp.OriginTime[ViewInterp.CurrentOrigin & ORIGIN_MASK] = pparams->time;
		ViewInterp.CurrentOrigin++;

		lastorg = pparams->simorg;
	}

	if( cl_vsmoothing->value && pparams->smoothing && ( pparams->maxclients > 1 ))
	{
		int i, foundidx;
		float t;

		if( cl_vsmoothing->value < 0.0f )
			CVAR_SET_FLOAT( "cl_vsmoothing", 0.0 );

		t = pparams->time - cl_vsmoothing->value;

		for( i = 1; i < ORIGIN_MASK; i++ )
		{
			foundidx = ViewInterp.CurrentOrigin - 1 - i;

			if( ViewInterp.OriginTime[foundidx & ORIGIN_MASK] <= t )
				break;
		}

		if( i < ORIGIN_MASK &&  ViewInterp.OriginTime[foundidx & ORIGIN_MASK] != 0.0f )
		{
			// Interpolate
			Vector neworg;
			double dt, frac;

			dt = ViewInterp.OriginTime[(foundidx + 1) & ORIGIN_MASK] - ViewInterp.OriginTime[foundidx & ORIGIN_MASK];
			if( dt > 0.0f )
			{
				frac = ( t - ViewInterp.OriginTime[foundidx & ORIGIN_MASK] ) / dt;
				delta = ViewInterp.Origins[( foundidx + 1 ) & ORIGIN_MASK] - ViewInterp.Origins[foundidx & ORIGIN_MASK];
				frac = Q_min( 1.0, frac );

				neworg = ViewInterp.Origins[foundidx & ORIGIN_MASK] + delta * frac;

				// dont interpolate large changes (less than 64 units)
				if( delta.Length() < 64 )
				{
					delta = neworg - pparams->simorg;
					pparams->simorg += delta;
					pparams->vieworg += delta;
					view->origin += delta;
				}
			}
		}
	}
}

//==========================
// V_CalcFirstPersonRefdef
//==========================
void V_CalcFirstPersonRefdef( struct ref_params_s *pparams )
{
	V_DriftPitch( pparams );

	float bob = V_CalcBob( pparams );

	pparams->vieworg = pparams->simorg;
	pparams->vieworg += pparams->viewheight;
	pparams->vieworg.z += bob;

	pparams->viewangles = pparams->cl_viewangles;

	gEngfuncs.V_CalcShake();
	gEngfuncs.V_ApplyShake( pparams->vieworg, pparams->viewangles, 1.0f );

	V_CalcSendOrigin( pparams );

	float waterOffset = V_CalcWaterLevel( pparams );
	pparams->vieworg[2] += waterOffset;

	V_CalcViewRoll( pparams );
	V_AddIdle( pparams );

	// offsets
	AngleVectors( pparams->cl_viewangles, pparams->forward, pparams->right, pparams->up );

	// RTN Fase 5: Lean (Q/E) - Tarkov-style subtle camera roll + lateral offset
	if( pparams->cmd )
	{
		int leanDir = 0;
		if( pparams->cmd->buttons & IN_ALT1 ) leanDir = -1;  // Q = left
		else if( pparams->cmd->buttons & IN_CANCEL ) leanDir = 1;  // E = right

		// RTN: alcance lateral limitado por TRACE (mesma conta do servidor,
		// player.cpp) - o lean agora passa do hull (16u), entao sem isso o olho
		// atravessaria parede. Parede perto = lean menor (e roll proporcional).
		float flReach = RTN_LEAN_OFFSET;
		if( leanDir != 0 )
		{
			const float flSpan = RTN_LEAN_OFFSET + RTN_LEAN_WALL_MARGIN;
			Vector vLeanEnd = pparams->vieworg + pparams->right * ( (float)leanDir * flSpan );
			pmtrace_t *trLean = gEngfuncs.PM_TraceLine( pparams->vieworg, vLeanEnd, PM_TRACELINE_PHYSENTSONLY, 2, -1 );
			flReach = bound( 0.0f, trLean->fraction * flSpan - RTN_LEAN_WALL_MARGIN, RTN_LEAN_OFFSET );
		}

		// RTN fix: sem roll mirado. O viewmodel e desenhado com um FOV
		// diferente do da camera (cl_viewmodel_fov, pro zoom nao mudar o
		// tamanho da arma - ver ApplyIronSightTransition() em mp5.cpp), entao
		// girar os dois pelo mesmo angulo NAO reconcilia perfeitamente na
		// tela: a mira de ferro visualmente "foge" do centro conforme o roll
		// aumenta, mesmo o tiro continuando reto (GetCameraOrientation() usa
		// view angles sem esse roll nos dois lados - o lean sempre foi so
		// cosmetico). Testado em jogo (rtn_lean_roll 0): sem o roll, a mira
		// fica no lugar. O deslocamento lateral (abaixo) continua normal -
		// so o roll e suprimido, e so enquanto mirado.
		//
		// RTN_IsCurrentSpreadIronSight() (client/rtn_crosshair_state.h), nao
		// RTN_IsIronSightActive() (gl_postprocess.cpp): a primeira versao
		// dependia da mensagem de rede gmsgIronSight (hud_msg.cpp) pro DOF -
		// se essa mensagem nao chegasse de volta com 0 por qualquer motivo
		// (perda de pacote, ordem, etc), o roll ficava suprimido PRA SEMPRE,
		// mesmo sem estar mirando (foi o que o user reportou: "e como se o
		// rtn_lean_roll estivesse desligado"). RTN_IsCurrentSpreadIronSight()
		// e recalculado TODO FRAME, localmente, por UpdateSpreadState() em
		// mp5.cpp (ShouldWeaponIdle() desta arma sempre true) - sem rede
		// nenhuma envolvida, mesma fonte que ja alimenta a mira dinamica.
		// RTN_HasCurrentSpread() protege o frame antes da arma rodar a
		// primeira vez (senao comecaria presumindo mirado = sem roll).
		bool bAimingNow = RTN_HasCurrentSpread() && RTN_IsCurrentSpreadIronSight();
		float targetRoll = bAimingNow ? 0.0f
			: (float)leanDir * rtn_lean_roll->value * ( flReach / RTN_LEAN_OFFSET );
		g_flLeanRoll += (targetRoll - g_flLeanRoll) * Q_min( 1.0f, pparams->frametime * 10.0f );
		if( fabs( g_flLeanRoll - targetRoll ) < 0.05f ) g_flLeanRoll = targetRoll;
		pparams->viewangles[ROLL] += g_flLeanRoll;

		// lateral eye offset (visual, complements server view_ofs lean)
		float targetOffset = (float)leanDir * flReach;  // igual ao view_ofs do servidor (player.cpp)
		g_flLeanOffset += (targetOffset - g_flLeanOffset) * Q_min( 1.0f, pparams->frametime * 10.0f );
		if( fabs( g_flLeanOffset - targetOffset ) < 0.05f ) g_flLeanOffset = targetOffset;
		pparams->vieworg += pparams->right * g_flLeanOffset;  // olho desloca ate RTN_LEAN_OFFSET (24u)
	}

	cl_entity_t *view = GET_VIEWMODEL();
	Vector lastAngles = view->angles = pparams->cl_viewangles;

	V_CalcGunAngle( pparams );

	// use predicted origin as view origin.
	view->origin = pparams->simorg;      
	view->origin += pparams->viewheight;
	view->origin.z += waterOffset;

	// Let the viewmodel shake at about 10% of the amplitude
	gEngfuncs.V_ApplyShake( view->origin, view->angles, 0.9f );

	view->origin += pparams->forward * bob * 0.4f;
	view->origin.z += bob;

	view->angles[PITCH] -= bob * 0.3f;
	view->angles[YAW] -= bob * 0.5f;
	view->angles[ROLL] -= bob * 1.0f;
	view->origin.z -= 1;

	// RTN F5 RIG UNIFICADO: viewmodel acompanha a câmera EXATAMENTE (mesmo roll + mesmo offset).
	// Antes era 0.5x -> arma ficava "em pé reto" enquanto a câmera inclinava (bug do cano defasado).
	view->angles[ROLL] += g_flLeanRoll;
	view->origin += pparams->right * g_flLeanOffset;  // 1.0x: cano visual alinhado com o centro da tela

	// fudge position around to keep amount of weapon visible
	// roughly equal with different FOV
	if( pparams->viewsize == 110 )
	{
		view->origin[2] += 1;
	}
	else if( pparams->viewsize == 100 )
	{
		view->origin[2] += 2;
	}
	else if( pparams->viewsize == 90 )
	{
		view->origin[2] += 1;
	}
	else if( pparams->viewsize == 80 )
	{
		view->origin[2] += 0.5;
	}

	// RTN: sobe o viewmodel enquanto mirado, para o alho de mira do modelo
	// bater com o ponto de impacto (que sempre sai da camera - ver o
	// comentario grande em cl_ironsight_raise, V_Init). Aplicado ANTES do
	// ViewModelLag de proposito: assim o levantar da arma participa da MESMA
	// suavizacao que o resto do movimento do viewmodel, em vez de "colar" de
	// forma seca por cima.
	view->origin += pparams->up * ( g_flIronSightRaise * cl_ironsight_raise->value );

	V_CalcViewModelLag( pparams, view->origin, view->angles, lastAngles );

	// RTN: pose de sprint (depois do lag; ver V_ApplySprintPose)
	V_ApplySprintPose( pparams, view->origin, view->angles );

	// RTN F10: no modo PERNAS o corpo desce para o CHAO - a origem do
	// viewmodel fica na altura dos olhos (~28u), mas o player.mdl tem a
	// origem nos pes; sem isso o corpo seria desenhado "em pe" a partir
	// da camera (invisivel/estranho ao olhar para baixo).
	if( g_bRTNLegs )
		view->origin[2] -= 28.0f;
		
	pparams->viewangles += pparams->punchangle;

	// RTN F10: micro-shake EXTREMAMENTE LEVE no dano (disparado pelo CHudStatus
	// via g_flRTNShakeTime). Tremor de alta frequencia, amplitude <= 0.35 graus,
	// decai em 0.15s - estilo Tarkov (sutil, nao atrapalha a mira).
	extern float g_flRTNShakeTime;
	{
		float fShakeElapsed = pparams->time - g_flRTNShakeTime;
		if( fShakeElapsed >= 0.0f && fShakeElapsed < 0.15f )
		{
			float fAmp = ( 1.0f - fShakeElapsed / 0.15f ) * 0.35f;
			float fPhase = pparams->time * 45.0f;
			pparams->viewangles[0] += sin( fPhase ) * fAmp;
			pparams->viewangles[1] += cos( fPhase * 0.6f ) * fAmp;
		}
	}

	static float lasttime, oldz = 0;

	if( !pparams->smoothing && pparams->onground && pparams->simorg[2] - oldz > 0.0f )
	{
		float steptime;
		
		steptime = pparams->time - lasttime;
		if( steptime < 0 ) steptime = 0;

		oldz += steptime * 150.0f;

		if( oldz > pparams->simorg[2] )
			oldz = pparams->simorg[2];
		if( pparams->simorg[2] - oldz > pparams->movevars->stepsize )
			oldz = pparams->simorg[2] - pparams->movevars->stepsize;

		pparams->vieworg[2] += oldz - pparams->simorg[2];
		view->origin.z += oldz - pparams->simorg[2];
	}
	else
	{
		oldz = pparams->simorg[2];
	}

	lasttime = pparams->time;

	// smooth player view in multiplayer
	V_InterpolatePos( pparams );
}

//==========================
// V_CalcRefdef
//==========================
void V_CalcRefdef( struct ref_params_s *pparams )
{
	// store a local copy in case we need to calc firstperson later
	memcpy( &tr.viewparams, pparams, sizeof( ref_params_t ));

	is_paused = pparams->paused != 0;
	if( is_paused ) 
		return;

	if( pparams->intermission )
	{
		V_CalcIntermisionRefdef( pparams );
	}
	else if( pparams->viewentity > pparams->maxclients )
	{
		V_CalcCameraRefdef( pparams );
	}
	else if( gHUD.m_iCameraMode )
	{
		V_CalcThirdPersonRefdef( pparams );
	}
	else
	{
		V_CalcFirstPersonRefdef( pparams );
	}
}
