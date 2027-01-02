/*
r_cvars.cpp - renderer console variables list
Copyright (C) 2011 Uncle Mike

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

#include "gl_cvars.h"
#include "enginecallback.h"

cvar_t *r_test;	// just cvar for testify new effects
cvar_t *r_stencilbits;
cvar_t *r_drawentities;
cvar_t *gl_extensions;
cvar_t *gl_debug_verbose;
cvar_t *cv_dynamiclight;
cvar_t *r_detailtextures;
cvar_t *r_lighting_ambient;
cvar_t *r_lightstyle_lerping;
cvar_t *r_lighting_extended;
cvar_t *r_occlusion_culling;
cvar_t *r_show_lightprobes;
cvar_t *r_show_cubemaps;
cvar_t *r_show_viewleaf;
cvar_t *r_show_luminance;
cvar_t *cv_crosshair;
cvar_t *r_shadows;
cvar_t *r_fullbright;
cvar_t *r_draw_beams;
cvar_t *r_overview;
cvar_t *r_novis;
cvar_t *r_nocull;
cvar_t *r_lockpvs;
cvar_t *r_lockfrustum;
cvar_t *gl_hdr;
cvar_t *r_tonemap;
cvar_t *r_bloom;
cvar_t *r_bloom_scale;
cvar_t *r_dof;
cvar_t *r_dof_hold_time;
cvar_t *r_dof_change_time;
cvar_t *r_dof_focal_length;
cvar_t *gl_hbao;			// RTN: HBAO
cvar_t *gl_hbao_radius;
cvar_t *gl_hbao_intensity;
cvar_t *gl_hbao_bias;
cvar_t *gl_hbao_debug;
cvar_t *gl_lensdirt;		// RTN F10
cvar_t *gl_lensdirt_scale;	// RTN F10
cvar_t *gl_lensdirt_threshold;	// RTN F10
cvar_t *gl_lensdirt_debug;	// RTN F10
cvar_t *gl_waterdrops;		// RTN: gotas de chuva na tela
cvar_t *gl_waterdrops_intensity;	// RTN: multiplicador da densidade de gotas
cvar_t *gl_fog_density_scale;	// RTN: calibragem do fog do mod
cvar_t *gl_fog_sky_blend;	// RTN: quanto o fog cobre o skybox
cvar_t *gl_fog_debug;		// RTN: diagnostico - ver comentario no CVAR_REGISTER abaixo
cvar_t *gl_fog_debug_color;
cvar_t *gl_fog_debug_density;
cvar_t *gl_fog_start;			// RTN: fog com forma
cvar_t *gl_fog_height_density;	// RTN: fog de altura
cvar_t *gl_fog_height_start;	// RTN: fog de altura
cvar_t *gl_fog_height_falloff;	// RTN: fog de altura
cvar_t *gl_fog_sky_horizon;		// RTN: horizonte no ceu
cvar_t *gl_sky_clouds;			// RTN: nuvem animada no skybox
cvar_t *gl_sky_clouds_scale;		// RTN: nuvem animada - tiling
cvar_t *gl_sky_clouds_speed;		// RTN: nuvem animada - velocidade
cvar_t *gl_sky_clouds_tint;		// RTN: nuvem animada - tingimento pela cor do sol/ceu
cvar_t *gl_sky_clouds_opacity;		// RTN: nuvem animada - opacidade
cvar_t *r_dof_fstop;
cvar_t *r_dof_debug;
cvar_t *r_pvs_radius;
cvar_t *r_allow_mirrors;
cvar_t *r_allow_portals;
cvar_t *r_allow_screens;
cvar_t *r_allow_3dsky;
cvar_t *cv_renderer;
cvar_t *cv_brdf;
cvar_t *cv_bump;
cvar_t *cv_bumpvecs;
cvar_t *cv_specular;
cvar_t *cv_parallax;
cvar_t *cv_decals;
cvar_t *cv_realtime_puddles;
cvar_t *cv_shadow_offset;
cvar_t *r_cubemap;
cvar_t *r_cubemap_realtime;
cvar_t *cv_cube_lod_bias;
cvar_t *gl_alpha2coverage;
cvar_t *cv_gamma;
cvar_t *cv_brightness;
cvar_t *cv_water;
cvar_t *cv_decalsdebug;
cvar_t *cv_show_tbn;
cvar_t *cv_nosort;
cvar_t *r_lightmap;
cvar_t *r_speeds;
cvar_t *r_decals;
cvar_t *r_studio_decals;
cvar_t *r_hand;
cvar_t *r_sunshadows;
cvar_t *r_sun_allowed;
cvar_t *r_sun_daytime;
cvar_t *rtn_flashlight_fov;
cvar_t *rtn_flashlight_fov_close;
cvar_t *rtn_flashlight_intensity;
cvar_t *r_shadow_split_weight;
cvar_t *r_wireframe;
cvar_t *r_lightstyles;
cvar_t *r_polyoffset;
cvar_t *r_dynamic;
cvar_t *r_finish;
cvar_t *r_clear;
cvar_t *r_grass;
cvar_t *r_grass_alpha;
cvar_t *r_grass_lighting;
cvar_t *r_grass_shadows;
cvar_t *r_grass_fade_start;
cvar_t *r_grass_fade_dist;
cvar_t *r_scissor_glass_debug;
cvar_t *r_scissor_light_debug;
cvar_t *r_showlightmaps;
cvar_t *r_recursion_depth;
cvar_t *r_shadowmap_size;
cvar_t *r_pssm_show_split;
cvar_t *r_renderplayershadow;
cvar_t *v_sunshafts;
cvar_t *v_glows;
cvar_t *v_posteffects;
cvar_t *r_postfx_enable;

void R_InitializeConVars()
{
	// setup some engine cvars for custom rendering
	r_shadows = CVAR_REGISTER("r_shadows", "4", FCVAR_ARCHIVE);
	r_shadow_split_weight = CVAR_REGISTER("r_pssm_split_weight", "0.9", FCVAR_ARCHIVE);
	r_pssm_show_split = CVAR_REGISTER("r_pssm_show_split", "0", 0); // debug feature
	r_scissor_glass_debug = CVAR_REGISTER("r_scissor_glass_debug", "0", FCVAR_ARCHIVE);
	r_scissor_light_debug = CVAR_REGISTER("r_scissor_light_debug", "0", FCVAR_ARCHIVE);
	r_recursion_depth = CVAR_REGISTER("gl_recursion_depth", "1", FCVAR_ARCHIVE);
	r_showlightmaps = CVAR_REGISTER("r_showlightmaps", "0", 0);

	// setup some engine cvars for custom rendering
	r_test = CVAR_GET_POINTER("gl_test");
	cv_nosort = CVAR_GET_POINTER("gl_nosort");
	r_overview = CVAR_GET_POINTER("dev_overview");
	r_fullbright = CVAR_GET_POINTER("r_fullbright");
	r_drawentities = CVAR_GET_POINTER("r_drawentities");
	gl_extensions = CVAR_GET_POINTER("gl_allow_extensions");
	r_finish = CVAR_GET_POINTER("gl_finish");
	cv_crosshair = CVAR_GET_POINTER("crosshair");
	r_lighting_ambient = CVAR_GET_POINTER("r_lighting_ambient");
	r_lightstyle_lerping = CVAR_GET_POINTER("cl_lightstyle_lerping");
	r_lighting_extended = CVAR_GET_POINTER("r_lighting_extended");
	r_draw_beams = CVAR_GET_POINTER("cl_draw_beams");
	r_detailtextures = CVAR_GET_POINTER("r_detailtextures");
	r_speeds = CVAR_GET_POINTER("r_speeds");
	r_novis = CVAR_GET_POINTER("r_novis");
	r_nocull = CVAR_GET_POINTER("r_nocull");
	r_lockpvs = CVAR_GET_POINTER("r_lockpvs");
	r_lockfrustum = CVAR_GET_POINTER("r_lockfrustum");
	r_pvs_radius = CVAR_GET_POINTER("r_pvs_radius");
	r_wireframe = CVAR_GET_POINTER("gl_wireframe");
	r_lightmap = CVAR_GET_POINTER("r_lightmap");
	r_decals = CVAR_GET_POINTER("r_decals");
	r_clear = CVAR_GET_POINTER("gl_clear");
	r_dynamic = CVAR_GET_POINTER("r_dynamic");
	cv_gamma = CVAR_GET_POINTER("gamma");
	cv_brightness = CVAR_GET_POINTER("brightness");
	r_polyoffset = CVAR_GET_POINTER("gl_polyoffset");

	v_glows = CVAR_REGISTER("gl_glows", "1", FCVAR_ARCHIVE);
	gl_hdr = CVAR_REGISTER("gl_hdr", "1", FCVAR_GLCONFIG);
	r_dof = CVAR_REGISTER("r_dof", "1", FCVAR_ARCHIVE);
	r_dof_hold_time = CVAR_REGISTER("r_dof_hold_time", "0.2", FCVAR_ARCHIVE);
	r_dof_change_time = CVAR_REGISTER("r_dof_change_time", "0.8", FCVAR_ARCHIVE);
	r_dof_focal_length = CVAR_REGISTER("r_dof_focal_length", "600.0", FCVAR_ARCHIVE);
	r_dof_fstop = CVAR_REGISTER("r_dof_fstop", "8", FCVAR_ARCHIVE);
	r_dof_debug = CVAR_REGISTER("r_dof_debug", "0", FCVAR_ARCHIVE);

	cv_renderer = CVAR_REGISTER("gl_renderer", "1", FCVAR_CLIENTDLL | FCVAR_ARCHIVE);
	gl_debug_verbose = CVAR_REGISTER("gl_debug_verbose", "1", FCVAR_CLIENTDLL | FCVAR_ARCHIVE);
	cv_bump = CVAR_REGISTER("gl_bump", "1", FCVAR_ARCHIVE);
	cv_bumpvecs = CVAR_REGISTER("bump_vecs", "0", 0);
	cv_specular = CVAR_REGISTER("gl_specular", "1", FCVAR_ARCHIVE);
	cv_dynamiclight = CVAR_REGISTER("gl_dynlight", "1", FCVAR_ARCHIVE);
	cv_parallax = CVAR_REGISTER("gl_parallax", "2", FCVAR_ARCHIVE);
	cv_shadow_offset = CVAR_REGISTER("gl_shadow_offset", "0.02", FCVAR_ARCHIVE);
	cv_cube_lod_bias = CVAR_REGISTER("gl_cube_lod_bias", "3", FCVAR_ARCHIVE);
	gl_alpha2coverage = CVAR_REGISTER("gl_alpha2coverage", "1", FCVAR_GLCONFIG);
	cv_water = CVAR_REGISTER("gl_waterblur", "1", FCVAR_ARCHIVE);
	cv_decalsdebug = CVAR_REGISTER("gl_decals_debug", "0", FCVAR_ARCHIVE);
	cv_realtime_puddles = CVAR_REGISTER("gl_realtime_puddles", "0", FCVAR_ARCHIVE);
	r_cubemap = CVAR_REGISTER("r_cubemap_reflection", "1", FCVAR_ARCHIVE);
	r_cubemap_realtime = CVAR_REGISTER("r_cubemap_realtime", "0", FCVAR_ARCHIVE);
	r_sunshadows = CVAR_REGISTER("gl_sun_shadows", "1", FCVAR_ARCHIVE);
	r_sun_allowed = CVAR_REGISTER("r_sun_allowed", "0", FCVAR_ARCHIVE);
	r_sun_daytime = CVAR_REGISTER("r_sun_daytime", "12", FCVAR_CLIENTDLL);
	// RTN: lanterna do jogador (antes fixo no codigo: cone 35, +30 perto de
	// parede, intensidade 1.4). Valor 35 / 30 / 1.4 = comportamento antigo.
	// Padroes 60 / 30 / 5.5 = calibrados em jogo pelo dono do projeto.
	rtn_flashlight_fov = CVAR_REGISTER("rtn_flashlight_fov", "60", FCVAR_ARCHIVE);
	rtn_flashlight_fov_close = CVAR_REGISTER("rtn_flashlight_fov_close", "30", FCVAR_ARCHIVE);
	rtn_flashlight_intensity = CVAR_REGISTER("rtn_flashlight_intensity", "5.5", FCVAR_ARCHIVE);
	// RTN: lanterna do grunt (env_dynlight com CF_GUNLIGHT): inclinacao do feixe
	// pra baixo (graus), altura em relacao aos olhos e avanco a frente (unidades)
	CVAR_REGISTER("rtn_grunt_light_pitch", "10", FCVAR_ARCHIVE);
	CVAR_REGISTER("rtn_grunt_light_up", "-10", FCVAR_ARCHIVE);
	CVAR_REGISTER("rtn_grunt_light_fwd", "14", FCVAR_ARCHIVE);
	r_renderplayershadow = CVAR_REGISTER("r_renderplayershadow", "1", FCVAR_ARCHIVE);
	r_shadowmap_size = CVAR_REGISTER("gl_shadowmap_size", "1024", FCVAR_ARCHIVE);
	r_occlusion_culling = CVAR_REGISTER("r_occlusion_culling", "0", FCVAR_ARCHIVE);
	r_show_lightprobes = CVAR_REGISTER("r_show_lightprobes", "0", FCVAR_ARCHIVE);
	r_show_cubemaps = CVAR_REGISTER("r_show_cubemaps", "0", FCVAR_ARCHIVE);
	r_show_viewleaf = CVAR_REGISTER("r_show_viewleaf", "0", FCVAR_ARCHIVE);
	r_show_luminance = CVAR_REGISTER("r_show_luminance", "0", FCVAR_ARCHIVE);
	cv_decals = CVAR_REGISTER("gl_decals", "1", FCVAR_ARCHIVE);
	r_lightstyles = CVAR_REGISTER("gl_lightstyles", "1", FCVAR_ARCHIVE);
	r_allow_mirrors = CVAR_REGISTER("gl_allow_mirrors", "1", FCVAR_ARCHIVE);
	r_allow_portals = CVAR_REGISTER("gl_allow_portals", "1", FCVAR_ARCHIVE);
	r_allow_screens = CVAR_REGISTER("gl_allow_screens", "1", FCVAR_ARCHIVE);
	r_allow_3dsky = CVAR_REGISTER("gl_allow_3dsky", "1", FCVAR_ARCHIVE);
	r_studio_decals = CVAR_REGISTER("r_studio_decals", "32", FCVAR_ARCHIVE);
	cv_show_tbn = CVAR_REGISTER("gl_show_basis", "0", FCVAR_ARCHIVE);
	cv_brdf = CVAR_REGISTER("r_lighting_brdf", "0", FCVAR_ARCHIVE);

	r_grass = CVAR_REGISTER("r_grass", "1", FCVAR_ARCHIVE);
	r_grass_alpha = CVAR_REGISTER("r_grass_alpha", "0.5", FCVAR_ARCHIVE);
	r_grass_lighting = CVAR_REGISTER("r_grass_lighting", "1", FCVAR_ARCHIVE);
	r_grass_shadows = CVAR_REGISTER("r_grass_shadows", "1", FCVAR_ARCHIVE);
	// RTN: alcance do mato ampliado (era 1024 / 2048): tamanho cheio ate 2048u,
	// some em 4096u. Tambem fixado em userconfig.d/rtn.cfg (sobrescreve o config.cfg salvo).
	r_grass_fade_start = CVAR_REGISTER("r_grass_fade_start", "2048", FCVAR_ARCHIVE);
	r_grass_fade_dist = CVAR_REGISTER("r_grass_fade_dist", "2048", FCVAR_ARCHIVE);

	// RTN: multiplicador sobre a density do 'fog R G B D' do worldspawn.
	// Existe para calibrar nevoa OLHANDO A TELA - achar o valor rodando o jogo e
	// so depois gravar o D definitivo no mapa. Antes essa calibragem vivia num
	// #define (SKY_FOG_DENSITY_FACTOR, gl_rmisc.cpp), o que exigia recompilar a
	// dll a cada tentativa - e foi assim que um x10 provisorio acabou virando
	// permanente sem ninguem revisar.
	//
	// 2.5 com o D=10 do mapa da density 0.00125: 50% de nevoa a ~800u (20 m),
	// 90% a ~2650u (67 m). Referencias para ajustar:
	//     1.0  = PrimeXT puro       50% a 2000u (51 m)  - quase sem nevoa
	//     2.5  = padrao do RTN      50% a  800u (20 m)
	//     5.0  =                    50% a  400u (10 m)
	//    10.0  = o que estava aqui  50% a  200u (5 m)   - sufocante
	//
	// PADRAO ATUAL = 1.6 (calibrado em jogo pelo usuario na zone04, 2026-11; era 2.5).
	gl_fog_density_scale = CVAR_REGISTER("gl_fog_density_scale", "1.6", FCVAR_ARCHIVE);

	// RTN: teto de quanto o fog cobre o SKYBOX (0..1). O ceu esta no infinito,
	// entao nao existe distancia com que calcular a nevoa nele - o unico
	// controle possivel e o peso da mistura. O shader antes SUBSTITUIA o ceu
	// pela cor do fog sempre que houvesse fog, o que fazia o skybox sumir por
	// completo em qualquer densidade.
	//     1.0  = comportamento antigo, ceu totalmente coberto
	//     0.85 = padrao: o fog domina, mas o ceu ainda se insinua
	//     0.0  = ceu limpo, sem fog nenhum
	// O valor efetivo acompanha gl_fog_density_scale: com o fog no minimo o ceu
	// quase nao e tocado.
	//
	// PADRAO ATUAL = 150 (calibrado em jogo pelo usuario, 2026-11) - fora da faixa
	// documentada de proposito. O peso final e skyBlend = blend * min(1, densidade
	// / 0.005) (gl_sky.cpp, UT_FOGPARAMS) e o shader faz clamp em 0..1. Com 150 o
	// produto passa de 1 para QUALQUER densidade real do mapa, entao o clamp
	// resolve para 1.0 e o ceu fica SEMPRE com cobertura maxima, sem depender da
	// densidade do fog. Com 1.0 (o maximo "documentado") o mesmo mapa (D=10,
	// scale 1.6 => densidade 0.0008) daria so ~16% de cobertura. Tratar 150 como
	// "1.0 sem escalar pela densidade" - se um dia isso virar um cvar proprio,
	// este valor deve ser migrado.
	gl_fog_sky_blend = CVAR_REGISTER("gl_fog_sky_blend", "150", FCVAR_ARCHIVE);

	// RTN: diagnostico do "fog sempre clareia pra branco" - a cor do fog so
	// muda recompilando o mapa (chave "fog" do worldspawn), entao nao dava pra
	// testar cor ao vivo. Com gl_fog_debug 1, R_UpdateFogParameters() ignora o
	// worldspawn inteiro e usa gl_fog_debug_color/density direto - troca
	// instantanea, sem build nem recompilar mapa. Nao arquivado de proposito
	// (ferramenta de diagnostico, nao preferencia - mesma logica do
	// rtn_hud_selectbar_gldebug em client/ammo.cpp).
	gl_fog_debug = CVAR_REGISTER("gl_fog_debug", "0", 0);
	gl_fog_debug_color = CVAR_REGISTER("gl_fog_debug_color", "255 0 255", 0);	// magenta: impossivel confundir com o por-do-sol
	gl_fog_debug_density = CVAR_REGISTER("gl_fog_debug_density", "0.01", 0);

	// RTN: fog com FORMA, nao so intensidade - ver a formula completa em
	// game_dir/glsl/fog.h. Motivacao: gl_fog_density_scale sozinho escala a
	// MESMA curva exponencial inteira (perto e longe juntos) - nao da pra
	// pedir "limpo por 500u, so ai comeca a fechar" nem "mais denso rente ao
	// chao pra esconder o horizonte". Os cvars abaixo dao essas duas formas
	// separadas da mistura de densidade.
	//
	// gl_fog_start: unidades sem NENHUM fog antes de comecar a curva
	// exponencial de sempre. 0 = comportamento identico a antes (fog comeca
	// no olho do jogador).
	gl_fog_start = CVAR_REGISTER("gl_fog_start", "0", FCVAR_ARCHIVE);

	// gl_fog_height_*: fog de altura, independente da distancia - a
	// intencao e imitar nevoa de verdade (rente ao chao, some com a altitude)
	// em vez de nevoa uniforme em qualquer direcao que se olhe. E o que
	// dissolve o horizonte gradualmente em vez de bater numa parede de cor.
	//   height_density: densidade EXTRA somada a de sempre, escalada por um
	//     fator que vale 1.0 no chao (height_start) e cai exponencialmente
	//     com a altura. 0 = desligado (default - precisa ligar por mapa).
	//   height_start: Z do mundo (unidades do mapa) onde o fog de altura esta
	//     no maximo - normalmente o piso da area que se quer disfarcar.
	//   height_falloff: quantas unidades de altura acima de height_start
	//     levam a densidade de altura a cair para ~37% (1/e). Maior = camada
	//     de nevoa mais alta/grossa; menor = camada mais rasteira.
	// Padroes atuais (calibrados em jogo pelo usuario na zone04, 2026-11): fog de
	// altura DESLIGADO (density 0). height_start 100.062 e o Z do chao da zone04 -
	// especifico daquele mapa e so tem efeito se height_density for > 0;
	// height_falloff 900 = camada alta (cobre as encostas laterais).
	gl_fog_height_density = CVAR_REGISTER("gl_fog_height_density", "0", FCVAR_ARCHIVE);
	gl_fog_height_start = CVAR_REGISTER("gl_fog_height_start", "100.062", FCVAR_ARCHIVE);
	gl_fog_height_falloff = CVAR_REGISTER("gl_fog_height_falloff", "900", FCVAR_ARCHIVE);

	// gl_fog_sky_horizon: hoje o skybox_fp.glsl mistura o fog com o MESMO peso
	// em qualquer ponto do domo (zenite = horizonte). Fog atmosferico de
	// verdade e muito mais denso perto do horizonte (o raio atravessa muito
	// mais "espessura" de atmosfera de lado que olhando pra cima) - e
	// exatamente essa falta de degrade que faz a transicao mundo->skybox ficar
	// visivel como uma linha/mancha em vez de se perder. 0..1: 0 = sem
	// gradiente (comportamento antigo, igual em qualquer direcao), 1 = so o
	// horizonte recebe o fog do ceu, zenite fica limpo.
	gl_fog_sky_horizon = CVAR_REGISTER("gl_fog_sky_horizon", "0.45", FCVAR_ARCHIVE);	// 0.45 calibrado em jogo (era 0.6)

	// gl_sky_clouds_*: camada de nuvem escorregando por cima do skybox de 6
	// faces pintado (client/render/gl_sky.cpp calcula o UV a partir de
	// tr.time). scale controla o tiling (nuvens maiores/menores), speed a
	// velocidade do deslocamento, opacity o quanto ela cobre o ceu de baixo.
	// Defaults calibrados e aprovados pelo usuario em teste real (scale/opacity
	// bem mais baixos que o primeiro palpite - nuvem grande e discreta, nao
	// um mosaico pequeno e chapado por cima do skybox pintado).
	gl_sky_clouds = CVAR_REGISTER("gl_sky_clouds", "1", FCVAR_ARCHIVE);
	// 2026-11: usuario recalibrou em jogo (era scale 0.08 / speed 0.006 / opacity 0.09).
	// A opacidade mais alta destacava a nuvem contra o terreno escuro da borda do mapa.
	gl_sky_clouds_scale = CVAR_REGISTER("gl_sky_clouds_scale", "0.05", FCVAR_ARCHIVE);
	gl_sky_clouds_speed = CVAR_REGISTER("gl_sky_clouds_speed", "0.005", FCVAR_ARCHIVE);
	gl_sky_clouds_opacity = CVAR_REGISTER("gl_sky_clouds_opacity", "0.05", FCVAR_ARCHIVE);

	// gl_sky_clouds_tint: a nuvem era mix() para vec3(1.0), branco puro, que
	// ignora a iluminacao do ceu - num por-do-sol ela clareia e dessatura o
	// fundo. Agora o matiz vem de u_LightDiffuse (cor do sol, ou ambiente do
	// ceu se o mapa nao tem sol), normalizado para o canal maior = 1.0, entao
	// SO O MATIZ muda, o brilho continua o mesmo de antes.
	// 0 = branco puro (comportamento antigo), 1 = totalmente tingida.
	gl_sky_clouds_tint = CVAR_REGISTER("gl_sky_clouds_tint", "1.0", FCVAR_ARCHIVE);
}

