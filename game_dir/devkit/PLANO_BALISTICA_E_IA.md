# Plano: balística, IA e "vida da Zona" — RTN

**Status: PLANO, nada aqui está implementado.** Escrito a partir de uma leitura do código
(`combat.cpp`, `weapons.cpp`, `hgrunt.cpp`, `defaultai.cpp`, `nodes.cpp`, `player.cpp`,
`gl_grass.cpp`, `scene_grass_vp.glsl`, `r_weather.cpp`) e de um debate com o dono do projeto.
Onde algo é inferência (não verificado no código), está marcado como **[inferência]**.

Contexto de design: mod **offline, PVE**, estilo "Zona" com inspiração em Tarkov, sem perder
a leitura clara do HL. Modelos e extensões do HL continuam. O engine (Xash3D-FWGS) **não**
é o alvo das mudanças: balística e IA moram em `server/` e `game_shared/`, que são código do mod.

## Decisões já tomadas

- **Sem projétil físico.** Tiro continua sendo um traço (hitscan).
- **Sem penetração de parede.** Custo desnecessário para o ganho.
- **Sem navmesh.** `GUIA_NODES_IA.md`: exigiria formato de dado novo e editor. Ficamos no
  grafo de nodes (`.nod`).

## Estado atual (verificado)

| Tema | Hoje |
|---|---|
| Tiro | Um `UTIL_TraceLine` por tiro (`CBaseEntity::FireBullets`, `combat.cpp`). Jogador/armas de script têm `FireBullets` próprio (RNG com seed p/ predição). |
| Impacto | `RTN_ResolveBulletImpact()` (`weapons.cpp`) é o núcleo **compartilhado** jogador/monstro. É o ponto único para mudar regra de impacto. |
| Dano por distância | **Não existe.** Só a dispersão do hgrunt piora com a distância (`RTN_ACCURACY_FALLOFF_*`). |
| Armadura do jogador | `pev->armorvalue` (`item_battery`), taxa fixa `ARMOR_RATIO 0.2` / `ARMOR_BONUS 0.5` (`player.cpp:353`). Sem classe, sem tipo de munição. |
| Armadura de monstro | Não existe (`combat.cpp:884`, `//!!!LATER - make armor consideration here`). |
| Tiro que passa perto do jogador | Sem efeito algum. |
| IA do hgrunt | Schedules completos: cobertura (node e lateral), supressão, granada, `EstablishLineOfFire`, reação a som. Squad com slots (`OccupySlot`). |
| Wander | `CHGrunt::WanderRandomly()`: cada grunt sorteia um node, 8–20 s, com coleira (`IsPastLeash`). **Só o hgrunt.** Sem grafo no mapa, não roda. |
| Flanco | Não há schedule de flanco. |
| Vento na grama | Balanço **fixo** no shader (`scene_grass_vp.glsl`): `sin/cos(position.z + RealTime*0.5)`, só nos vértices 1 e 2, só a menos de `GRASS_ANIM_DIST` (512). Sem direção nem força. |
| Vento da chuva | Existe em `r_weather.cpp` (`Rain.windX/windY`, vem de arquivo de chuva ou `env_rainmodify`). **Não está ligado à grama.** |

## Fase 1 — ganhos rápidos de balística

### 1.1 Tiro de raspão (near-miss)
Ao disparar um tiro de monstro, calcular a menor distância entre o segmento do tiro e o jogador.
Abaixo de um limiar: som de estalo de bala + tremor leve de câmera + (opcional) supressão.
- Onde: `CBaseEntity::FireBullets` (lado monstro).
- Cvars: `rtn_nearmiss` (liga/desliga), `rtn_nearmiss_dist`.

### 1.2 Dano por distância
Campos novos **por munição** em `ammodesc.txt`: distância de início da queda, distância final e
fração mínima de dano. Aplicado em `RTN_ResolveBulletImpact()`.
- Dano é aplicado no servidor **[inferência: confirmar que o cliente não calcula dano]**, então
  não deve quebrar a predição (que só precisa do mesmo espalhamento por seed).
- **Cuidado:** `ammodesc.txt` é CRLF — editar preservando `\r\n` (ver CLAUDE.md).
- Fallback: se o campo não existir, comportamento atual (sem queda).

## Fase 2 — armadura contra penetração de munição

- Cada **munição** ganha `penetration` (inteiro, ex. 1..6) no `ammodesc.txt`.
- Cada **colete** tem `armor class` (1..6) e durabilidade (reaproveita `armorvalue`).
- Regra simples: `pen >= class` → a maior parte do dano passa; `pen < class` → o colete
  absorve mais e perde durabilidade proporcional. Fórmula exata a calibrar em jogo.
- Hitgroup: colete só cobre tronco (`HITGROUP_CHEST`/`STOMACH`); cabeça e membros ignoram.
- Precisa de **itens novos** (ver decisão abaixo) e HUD para mostrar classe/durabilidade.
- Hgrunt também pode usar colete (classe por tipo de soldado), o que dá sentido à munição.

**Decisão em aberto:** coletes com classe (estilo Tarkov) **ou** placas coletáveis (estilo COD).
Recomendação: um único `item_vest` com keyvalue `armor_class`, durabilidade = `armorvalue`.
Placas seriam uma variação do mesmo sistema (cada placa = carga de durabilidade).

## Fase 3 — IA

Camadas sobre o que existe; **não** reescrever o sistema de schedules.

1. **Patrulha de squad.** O líder escolhe o destino; membros seguem em formação. Generalizar
   `WanderRandomly` para `CBaseMonster`. Destinos: nodes, ou `info_patrol`/zona (a definir).
   **[inferência]** ainda não verifiquei como o squad se comporta hoje ao andar em grupo
   (`squadmonster.cpp` não foi lido por completo).
2. **Flanco.** Membro ocupa um slot de flanco e escolhe um node com linha de visão ao inimigo
   a ≥ ~60° do eixo do squad, reaproveitando a base de `FindLineOfFire` (`monsters.cpp`).
3. **Personalidade por inimigo.** Coragem, pontaria, agressividade sorteadas no spawn
   (`DEFINE_FIELD` para sobreviver a save). Baixa de vida ou squad reduzido → recua/foge.
4. **Facções.** Relações entre grupos (via `IRelationship`) para inimigos se atacarem entre si.
   **[inferência]** não li a tabela de relações; confirmar que é extensível.
5. **Cobertura melhor.** Pontuar nós de cobertura; "pop-out" (sai, atira, volta).

**Ferramenta obrigatória antes de tudo:** cvar de debug (`rtn_ai_debug`) que desenha
squad/líder, destino, cobertura escolhida, slot de flanco e linha de visão. Sem isso, a
validação depende só de olhar.

## Fase 4 — Diretor de spawn

Sistema de mapa que decide **quem aparece, onde e quando**, em vez de tudo fixo no `.map`.
- Entidade de zona (`rtn_spawn_zone`, nome provisório) com: lista de *templates* de squad com
  pesos, mínimo/máximo ativos, tempo de reposição, distância mínima do jogador.
- Só spawna **fora da vista** do jogador (traço de visão + PVS) e só desativa/remove squads
  longe e fora da vista.
- Um **orçamento de ameaça** global limita quantos inimigos ativos existem ao mesmo tempo
  (também protege o limite de edicts — **[inferência: limite exato não verificado]**).
- Seed vem do tempo → cada partida diferente. Estado dentro de `DEFINE_FIELD` (save/load).
- Não é uma simulação completa de vida fora da tela; é um spawn/despawn em anel.

## Fase 5 — Clima e vento (render)

- **Vento paramétrico na grama:** novo uniform (direção + força + rajada) em vez do
  `sin/cos` fixo. Fonte: cvar/entidade de mapa, opcionalmente ligado ao `windX/windY` da chuva.
  Mudança pequena e contida (`scene_grass_vp.glsl`, `gl_grass.cpp`, `gl_shader.cpp/.h`).
- **Clima:** variação de fog/nuvens/céu por parâmetro (ver CLAUDE.md: não é dia/noite real).
- **Áudio por ambiente:** avaliar o DSP/`room_type` que o engine já tem **[inferência: não
  verificado o que o mod usa hoje]**.

## Árvores: modelos → impostores? (avaliação, não decisão)

- A grama **não é sprite**: é geometria (4 quads em cruz por "bush") gerada sobre superfícies
  do BSP por textura (`gl_grass.h`: até 256 texturas, 2048 bushes por superfície). Serve para
  espalhar vegetação rasteira, **não** para posicionar árvores individuais.
- Árvores provavelmente são `env_static` (modelo estático no cliente, sem edict)
  **[inferência: não há .mdl de árvore no repo; confirmar no mapa]**.
- Trocar tudo por billboards perde: volume visto de perto, iluminação/sombra coerentes, e
  a colisão (billboard não colide; precisaria de brush de clip à parte).
- Caminho sugerido: **LOD por distância** (modelo perto, impostor longe), e **só depois de
  medir** se as árvores são mesmo o gargalo de FPS. Sem medição, não mexer.

## Riscos

- O agente (Claude) **não consegue jogar sozinho**; a validação é em jogo, pelo dono do projeto.
  Por isso o `rtn_ai_debug` e logs (`ALERT at_aiconsole`) vêm primeiro.
- IA melhor + dano mais letal pode virar pico de dificuldade: ajustar por cvar/skill.
- Mudar o formato do `ammodesc.txt` afeta parser (`weaponscript.cpp`) e o fallback;
  manter campos novos opcionais.

## Ordem proposta

1. `rtn_ai_debug` (ferramenta)
2. Tiro de raspão + dano por distância
3. Patrulha de squad (hgrunt)
4. Flanco
5. Coletes/armadura
6. Diretor de spawn
7. Vento paramétrico da grama; avaliação de LOD de árvores após medir FPS

Tamanho (estimativa, não medição): 1, 2 e 7 pequenos; 3, 5 médios; 4 e 6 médios a grandes.
