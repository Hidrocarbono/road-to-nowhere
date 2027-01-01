/*
r_cvars.h - renderer console variables list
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

#ifndef R_CVARS_H
#define R_CVARS_H
#include "cvardef.h"
#include "gl_local.h"

void R_InitializeConVars();

extern cvar_t *r_test;	// just cvar for testify new effects
extern cvar_t *r_stencilbits;
extern cvar_t *r_drawentities;
extern cvar_t *gl_extensions;
extern cvar_t *gl_debug_verbose;
extern cvar_t *cv_dynamiclight;
extern cvar_t *r_detailtextures;
extern cvar_t *r_lighting_ambient;
extern cvar_t *r_lightstyle_lerping;
extern cvar_t *r_lighting_extended;
extern cvar_t *r_occlusion_culling;
extern cvar_t *r_show_lightprobes;
extern cvar_t *r_show_cubemaps;
extern cvar_t *r_show_viewleaf;
extern cvar_t *r_show_luminance;
extern cvar_t *cv_crosshair;
extern cvar_t *r_shadows;
extern cvar_t *r_fullbright;
extern cvar_t *r_draw_beams;
extern cvar_t *r_overview;
extern cvar_t *r_novis;
extern cvar_t *r_nocull;
extern cvar_t *r_lockpvs;
extern cvar_t *r_lockfrustum;
extern cvar_t *r_pvs_radius;
extern cvar_t *gl_hdr;
extern cvar_t *r_tonemap;
extern cvar_t *r_bloom;
extern cvar_t *r_bloom_scale;
extern cvar_t *r_dof;
extern cvar_t *r_dof_hold_time;
extern cvar_t *r_dof_change_time;
extern cvar_t *r_dof_focal_length;
extern cvar_t *gl_hbao;				// RTN: HBAO (oclusao ambiental em espaco de tela) on/off
extern cvar_t *gl_hbao_radius;		// RTN: HBAO - raio em unidades do mundo
extern cvar_t *gl_hbao_intensity;	// RTN: HBAO - forca do escurecimento
extern cvar_t *gl_hbao_bias;		// RTN: HBAO - folga contra auto-oclusao em superficie plana
extern cvar_t *gl_hbao_debug;		// RTN: HBAO - 1 = mostra so o AO
extern cvar_t *gl_lensdirt;			// RTN F10: lens dirt on/off
extern cvar_t *gl_lensdirt_scale;	// RTN F10: lens dirt intensidade
extern cvar_t *gl_lensdirt_threshold;	// RTN F10: lens dirt - brilho minimo p/ acender
extern cvar_t *gl_lensdirt_debug;	// RTN F10: lens dirt - mostra a textura sem mascara
extern cvar_t *gl_waterdrops;		// RTN: gotas de chuva na tela on/off
extern cvar_t *gl_waterdrops_intensity;	// RTN: multiplicador da densidade de gotas
extern cvar_t *gl_fog_density_scale;	// RTN: multiplicador da density do fog do mapa
extern cvar_t *gl_fog_sky_blend;	// RTN: teto de cobertura do fog sobre o skybox
extern cvar_t *gl_fog_debug;		// RTN: 1 = ignora o worldspawn, usa gl_fog_debug_color/density
extern cvar_t *gl_fog_debug_color;	// RTN: "R G B" 0-255, so quando gl_fog_debug 1
extern cvar_t *gl_fog_debug_density;	// RTN: mesma unidade de tr.fogDensity, so quando gl_fog_debug 1

// RTN: fog com forma - distancia inicial + fog de altura + horizonte no ceu.
// Ver o comentario grande em fog.h para a formula e client/CHANGELOG (ou o
// commit) para o antes/depois. Todos default pra "sem efeito" (0), exceto
// gl_fog_height_falloff (evita divisao por zero) e gl_fog_sky_horizon (ganho
// visivel de cara, como os outros cvars de fog do RTN ja calibrados).
extern cvar_t *gl_fog_start;			// RTN: distancia (unidades) sem fog nenhum antes de comecar a fechar
extern cvar_t *gl_fog_height_density;	// RTN: densidade EXTRA do fog de altura (0 = desligado)
extern cvar_t *gl_fog_height_start;	// RTN: Z do mundo onde o fog de altura esta no maximo (ex: chao)
extern cvar_t *gl_fog_height_falloff;	// RTN: unidades de altura pra densidade de altura cair ~63%
extern cvar_t *gl_fog_sky_horizon;		// RTN: 0..1, quanto o horizonte do ceu recebe mais fog que o zenite

// RTN: nuvem animada no skybox - segunda camada (clouds.tga) amostrada por
// cima do sky_color, com UV que escorrega com tr.time. Ver skybox_fp.glsl e
// utils/gen_clouds.py.
extern cvar_t *gl_sky_clouds;			// RTN: liga/desliga a camada de nuvem
extern cvar_t *gl_sky_clouds_scale;		// RTN: tiling da textura sobre o domo (maior = nuvens menores/mais numerosas)
extern cvar_t *gl_sky_clouds_speed;		// RTN: velocidade de deslocamento (unidades de UV por segundo)
extern cvar_t *gl_sky_clouds_tint;		// RTN: 0..1, quanto a nuvem leva a cor do sol/ceu em vez de branco puro
extern cvar_t *gl_sky_clouds_opacity;		// RTN: 0..1, o quanto a nuvem cobre o ceu por baixo dela
extern cvar_t *r_dof_fstop;
extern cvar_t *r_dof_debug;
extern cvar_t *r_allow_mirrors;
extern cvar_t *r_allow_portals;
extern cvar_t *r_allow_screens;
extern cvar_t *r_allow_3dsky;
extern cvar_t *cv_renderer;
extern cvar_t *cv_brdf;
extern cvar_t *cv_bump;
extern cvar_t *cv_bumpvecs;
extern cvar_t *cv_specular;
extern cvar_t *cv_parallax;
extern cvar_t *cv_decals;
extern cvar_t *cv_realtime_puddles;
extern cvar_t *cv_shadow_offset;
extern cvar_t *cv_cube_lod_bias;
extern cvar_t *gl_alpha2coverage;
extern cvar_t *cv_gamma;
extern cvar_t *cv_brightness;
extern cvar_t *cv_water;
extern cvar_t *cv_decalsdebug;
extern cvar_t *cv_show_tbn;
extern cvar_t *cv_nosort;
extern cvar_t *r_cubemap;
extern cvar_t *r_cubemap_realtime;
extern cvar_t *r_lightmap;
extern cvar_t *r_speeds;
extern cvar_t *r_decals;
extern cvar_t *r_studio_decals;
extern cvar_t *r_hand;
extern cvar_t *r_sunshadows;
extern cvar_t *r_sun_allowed;
extern cvar_t *r_sun_daytime;
extern cvar_t *rtn_flashlight_fov;
extern cvar_t *rtn_flashlight_fov_close;
extern cvar_t *rtn_flashlight_intensity;
extern cvar_t *r_shadow_split_weight;
extern cvar_t *r_wireframe;
extern cvar_t *r_lightstyles;
extern cvar_t *r_polyoffset;
extern cvar_t *r_dynamic;
extern cvar_t *r_finish;
extern cvar_t *r_clear;
extern cvar_t *r_grass;
extern cvar_t *r_grass_alpha;
extern cvar_t *r_grass_lighting;
extern cvar_t *r_grass_shadows;
extern cvar_t *r_grass_fade_start;
extern cvar_t *r_grass_fade_dist;
extern cvar_t *r_scissor_glass_debug;
extern cvar_t *r_scissor_light_debug;
extern cvar_t *r_showlightmaps;
extern cvar_t *r_recursion_depth;
extern cvar_t *r_shadowmap_size;
extern cvar_t *r_pssm_show_split;
extern cvar_t *r_renderplayershadow;
extern cvar_t *v_sunshafts;
extern cvar_t *v_glows;
extern cvar_t *v_posteffects;
extern cvar_t *r_postfx_enable;

#endif//R_CVARS_H
