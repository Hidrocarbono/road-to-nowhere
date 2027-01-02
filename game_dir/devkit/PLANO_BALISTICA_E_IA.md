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
| Armadura do jogador | `pev->armorvalue` (pickup `item_battery`, modelo `w_armour.mdl`), taxa fixa `ARMOR_RATIO 0.2` / `ARMOR_BONUS 0.5` (`player.cpp:353`). Sem classe, sem tipo de munição. |
| Armadura de monstro | Não existe (`combat.cpp:884`, `//!!!LATER - make armor consideration here`). |
| Tiro que passa perto do jogador | Sem efeito algum. |
| IA do hgrunt | Schedules completos: cobertura (node e lateral), supressão, granada, `EstablishLineOfFire`, reação a som. Squad com slots (`OccupySlot`). |
| Wander | `CHGrunt::WanderRandomly()`: cada grunt sorteia um node, 8–20 s, com coleira (`IsPastLeash`). **Só o hgrunt.** Sem grafo no mapa, não roda. |
| Flanco | Não há schedule de flanco. |
| Vento na grama | Balanço **fixo** no shader (`scene_grass_vp.glsl`): `sin/cos(position.z + RealTime*0.5)`, só nos vértices 1 e 2, só a menos de `GRASS_ANIM_DIST` (512). Sem direção nem força. |
| Vento da chuva | Existe em `r_weather.cpp` (`Rain.windX/windY`, vem de arquivo de chuva ou `env_rainmodify`). **Não está ligado à grama.** |

## Fase 1 — ganhos rápidos de balística

### 1.1 Tiro de raspão (near-miss) — IMPLEMENTADO na branch, compila, NÃO testado em jogo

Decisões do dono: só **áudio e câmera** (sem supressão na mira), tremor **leve**, som **sintetizado** por enquanto.

- **Onde:** `RTN_NearMissCheck()` em `server/combat.cpp`, chamado em `CBaseEntity::FireBullets` (lado
  monstro) depois do impacto. Condições: atirador é monstro, o `m_hEnemy` dele é o jogador, a bala **não**
  acertou o jogador, o ponto de maior aproximação à cabeça (`EyePosition`) cai **dentro** do segmento da
  bala, a menos de `rtn_nearmiss_dist` (padrão 100) e a mais de 150 do atirador. Tempo mínimo entre
  efeitos: 0,4 s.
- **Efeitos:** zunido em `UTIL_EmitAmbientSound` no ponto de maior aproximação (volume sobe com a
  proximidade, pitch 92–108) e `UTIL_ScreenShake` (amplitude 0,5–1× a cvar, 80 Hz, 0,2 s).
- **Cvars (servidor, sem archive):** `rtn_nearmiss` (1), `rtn_nearmiss_dist` (100),
  `rtn_nearmiss_shake` (0,8; 0 = sem tremor), `rtn_nearmiss_volume` (0,8).
- **Som:** `game_dir/sound/weapons/rtn_whiz1..3.wav` gerados por síntese (ruído com filtro passa-banda
  em varredura descendente ~5,5 kHz→1,9 kHz + estalo de 2 ms; 22050 Hz, 16 bit, mono). Conferi o
  espectro, **não consigo ouvir**: se soar ruim, trocar por `.wav` real mantendo os nomes. Gerador:
  não está no repo (script descartável).
- Pré-carregados em `world.cpp` junto com os `ric*.wav`.
- **Limitação conhecida:** um único contador de tempo global (jogo de 1 jogador).

### 1.2 Dano por distância — **REMOVIDO DO ESCOPO** (decisão do dono)
Auditoria: 16 unidades ≈ 1 pé (convenção Valve), então o alcance de 2048 dos monstros ≈ 39 m; nessa faixa
um fuzil quase não perde energia. O campo `Distance` do `ammodesc.txt` só existe em 4 munições (granadas)
e o parser apenas o lê. Só faria diferença em pistola/SMG/escopeta. Reavaliar só se aparecer o problema
"escopeta mata a 30 m".

## Fase 2 — colete, placas e penetração de munição (DECIDIDO)

### Decisões fechadas
- **Uma classe de colete só.** O jogador nasce **com colete** equipado.
- **Placas discretas** (estilo COD): o colete guarda N placas; cada placa absorve uma
  quantidade fixa de dano e **quebra inteira**. HUD mostra o número de placas.
- **Sem colete, sem proteção.** Colete equipado sem placa: protege pouco ou nada (a calibrar).
- **`item_armorplate`** (novo): pickup de uma placa, com teto de placas no colete.
  Modelo: **`models/w_armour.mdl`** (já existe no repo, é a placa).
- **`item_battery` deixa de ser armadura** e passa a recarregar **energia**: visão noturna
  (`m_iNVGBattery`, 0..100) e outros itens que consumam energia. Modelo original
  `models/w_battery.mdl` (também já existe no repo).
- O hgrunt hoje larga `item_battery` (`hgrunt.cpp:319`); passa a largar `item_armorplate`
  (e, se fizer sentido, `item_battery` ocasional).

### Decisões fechadas (rodada atual)
- **Colete sem placa protege 0%.** Colete equipado mas sem placa = sem proteção.
- **Inimigos SEM colete na primeira versão** (testar o sistema só do lado do jogador).
- **OBJETIVO DECLARADO: os inimigos também usarão colete e placas.** Não é opcional no
  roteiro; só fica para a etapa seguinte. Consequências a prever já no desenho:
  - A lógica de absorção precisa viver em função reutilizável (não presa a `CBasePlayer`),
    para o `CBaseMonster` chamar depois com o mesmo código. Hoje o dano de monstro
    (`combat.cpp:884`) não tem armadura; o ponto de entrada futuro é o `TraceAttack` do monstro.
  - O estado do colete do monstro (tem colete, nº de placas) deve ser campo salvo
    (`DEFINE_FIELD`), definido por keyvalue no mapa ou sorteio no spawn.
  - O **loot** muda: placa como drop do inimigo morto com colete (ver `hgrunt.cpp:319`).
  - **Efeito visual no inimigo** (faísca/`TE_ARMOR_RICOCHET`, som de impacto em placa),
    para o jogador perceber que o tiro foi absorvido; `TE_ARMOR_RICOCHET` já existe
    (`util.cpp:2147`).
  - Balanceamento: inimigo com colete exige munição mais forte do jogador; ajustar a
    tabela de penetração olhando os dois lados.

- **DECIDIDO: cabeça vira o ponto fraco.** O colete cobre só tronco (`HITGROUP_CHEST` e
  `HITGROUP_STOMACH`); cabeça e membros ignoram a placa. Vale para o jogador e, depois, para os
  inimigos com colete.
  - **Já existe no hgrunt** (`hgrunt.cpp:733-765`): o tiro na cabeça é **letal de primeira**
    (`flDamage = health + 1`), e há um **capacete** (hitgroup 11) que absorve 20 de dano fixo e
    faz ricochete se zerar o tiro. Ou seja, o inimigo **já tem** "armadura de cabeça" e "cabeça
    como ponto fraco" — o colete só acrescenta a proteção do tronco. Ao dar colete ao inimigo,
    **manter** a regra do headshot letal e do capacete.
  - **Multiplicadores por região** vêm do `skill.cfg`: `sk_player_head/chest/stomach/arm/leg` e
    `sk_monster_head/chest/...` (`gamerules.cpp:308-316`), aplicados **antes** da absorção do
    colete. A ordem de aplicação precisa ser fixada na implementação: hitgroup multiplica o dano,
    depois o colete absorve 85% ou 35% do resultado.
  - **Risco de esponja:** com o headshot já letal, o risco de o inimigo parecer "esponja" é
    baixo; mira alta resolve. O risco inverso é o jogador achar o colete do inimigo irrelevante
    se sempre mirar na cabeça — a IA deve dar motivos para não expor a cabeça (cobertura, Fase 3).

### Dano na cabeça dos inimigos — o que o código já faz (auditado)
| Onde | Regra |
|---|---|
| `CBaseMonster::TraceAttack` (`combat.cpp:1374`) | multiplica por `sk_monster_head` (valor do `skill.cfg`, ainda não conferido) |
| `CHGrunt::TraceAttack` (`hgrunt.cpp:733`) | capacete (hitgroup 11) absorve 20 fixos; tiro na cabeça vira dano = vida+1 (**letal**), exceto ricochete de capacete |
| `CZombie::TraceAttack` (`zombie.cpp:155`) | multiplica por `zomHead` e força dano = vida+1 (**letal**) |
| `CBarney::TraceAttack` (`barney.cpp:570`) | capacete absorve 20; sempre trata como cabeça |
| `CCerberus` (`cerberus.cpp:266`) | tiro na cabeça que mata troca o bodygroup (sem cabeça) |
| `CBasePlayer::TraceAttack` (`player.cpp:319`) | multiplica por `sk_player_head` |
- Conclusão: **nos inimigos principais (hgrunt, zombie) a cabeça já é letal de primeira**; o
  multiplicador `sk_monster_head` só afeta monstros sem regra própria.
- O capacete é subtraído do dano **bruto** antes do multiplicador de região do `skill.cfg`.
  Ao unificar com o colete, definir se o capacete passa a ser uma "placa de cabeça".

### Dano REAL dos inimigos hoje (auditado com o `skill.cfg` da pasta `valve`)
O `skill.cfg` em uso é o do Half-Life original (enviado pelo dono do projeto; bate com
`sk_battery` 15/15/10 medido no console). Valores por nível de dificuldade (skill 1 / 2 / 3):

| Tiro | Cvar | Skill 1 | Skill 2 | Skill 3 |
|---|---|---|---|---|
| Rifle do hgrunt (`BULLET_MONSTER_MP5`) | `sk_9mmAR_bullet` | **3** | 4 | 5 |
| Pistola de monstro (`BULLET_MONSTER_9MM`) | `sk_9mm_bullet` | 5 | 5 | 8 |
| Torreta (`BULLET_MONSTER_12MM`) | `sk_12mm_bullet` | 8 | 10 | 10 |
| Escopeta do hgrunt (por pellet; 3/5/6 pellets) | `sk_plr_buckshot` | 5 | 5 | 5 |

Multiplicadores de região (iguais nos 3 níveis): **cabeça ×3**, peito/abdômen/braço/perna ×1,
tanto para `sk_monster_*` quanto `sk_player_*`. Saúde do hgrunt: 50 / 50 / 80. Zombie: os
`sk_zombie_head/chest/...` **não estão no `skill.cfg`**; valem os padrões de `game.cpp`
(cabeça 2, demais 1) — sem problema.

**ACHADO IMPORTANTE:** o campo `MonsterDamage` do `ammodesc.txt` é **lido e nunca usado**
(`weaponscript.cpp:298` só faz o parse; nenhum outro código lê `.MonsterDamage`). O dano do
tiro do hgrunt vem **só do `skill.cfg`**, não da tabela por calibre (7, 5, 8, 10, 11, 13, 14...).
Logo:
1. A recalibração "por energia de boca" dos valores `MonsterDamage` **não tem efeito** nos
   inimigos hoje.
2. O `hgrunt` sempre atira `BULLET_MONSTER_MP5` (`hgrunt.cpp:978`), sem tipo de munição por
   inimigo. Para a penetração do colete diferenciar o tiro do inimigo, é preciso ligar o
   `FireBullets` do monstro a um tipo de munição/penetração (ex.: por tipo de arma do grunt).
3. Os números de durabilidade de placa discutidos antes (que assumiam 5–14 de dano por tiro de
   monstro) **devem ser recalibrados**: no skill 1, um tiro de rifle inimigo faz 3 de dano
   (9 na cabeça do jogador). A calibração da placa depende de decidir se `MonsterDamage`
   será ligado (tiros mais letais e variados) ou se fica o `skill.cfg` do HL.

### Ligar `MonsterDamage` ao dano dos inimigos (IMPLEMENTADO — compila, NÃO testado em jogo)
**Decisões do dono do projeto:** (1) grunt **sem** `weapon_script` mantém o dano do `skill.cfg`
(opt-in); (2) escala de dificuldade pela razão do `sk_9mmAR_bullet` (1,0 / 1,33 / 1,67);
(3) o **loot de munição é a munição do próprio hgrunt** (com `weapon_script`; sem ele, segue a
arma do jogador como antes).
**Onde está:** `server/monsters/hgrunt.cpp/.h` (`KeyValue`, `SetScriptWeapon`,
`HGrunt_AmmoClassnameForAmmoType`, tiro em `hgrunt.cpp` perto do `FireBullets`, `CHGruntRepel`
repassa o campo) e `game_dir/primext.fgd` (`weapon_script` em `monster_human_grunt` e
`monster_grunt_repel`). Só o **tiro de rifle** usa o script; a escopeta continua igual.
**Como testar:** pôr `weapon_script` = `weapon_m4` (ou outro `weapon_*.txt`) em um grunt; o dano
por tiro no skill 1 deve ser o `MonsterDamage` da munição (5.56 = 11); ao morrer (30% de chance
de loot, sorteio de munição) deve largar o pickup daquela munição. Sem o campo, nada muda.

**Proposta original (mantida como contexto):**
Cadeia proposta (a arma é a fonte única; a munição vem dela):
`weapon_script` (FGD, ex. `weapon_m4`) → `WeaponScript_FindWeaponByName()` → `primary_ammo`
(`"5.56"`) → `WeaponScript_FindAmmo()` → `MonsterDamage` (11).
- **FGD:** um campo novo em `monster_human_grunt` com o **nome da arma de script** (texto livre;
  `Choices` não enumera scripts dinamicamente). **Não** pôr campo de munição à parte: duplicaria
  a informação e permitiria combinações incoerentes (arma M4 com 7.62). `weapons` (bitmask:
  1=9mmAR, 2=HG, 4=GL, 8=shotgun) continua para granadas/escopeta (compatibilidade).
- **Código:** `CBaseEntity::FireBullets` já aceita dano explícito (`iDamage`, `combat.cpp:1413`);
  o ponto de troca é `hgrunt.cpp:978`. Guardar a munição resolvida em campo do grunt
  (`DEFINE_FIELD`). **`CHGruntRepel` precisa repassar o keyvalue** ao grunt que cria
  (`hgrunt.cpp:2709`).
- **Efeito colateral:** no ramo de dano explícito, `RTN_ResolveBulletImpact` **sempre** toca
  som/decal de impacto, mesmo em tiro com tracer (o ramo de fallback pulava). Mais decals/sons
  por tiro de inimigo.
- **Dificuldade:** `MonsterDamage` é número fixo; o `skill.cfg` dá 3/4/5 por nível. Sugestão:
  multiplicar por `sk_9mmAR_bullet(skill) / sk_9mmAR_bullet1` (1,0 / 1,33 / 1,67) para preservar
  a curva do HL.
- **Impacto de balanceamento:** se o grunt sem `weapon_script` passar a usar a munição `mp5`
  (`MonsterDamage` 8) em vez de 3, um tiro de rifle inimigo sobe ~2,7× (skill 1). Decisão:
  **manter o `skill.cfg` para grunts sem `weapon_script`** (opt-in seguro) ou mudar o padrão.
- **Visual:** o `hgrunt.mdl` só tem bodygroups `GUN_MP5`, `GUN_SHOTGUN`, `GUN_NONE`; arma de
  script (M4, Parafal) apareceria como MP5 até haver bodygroup novo **[inferência: não
  inspecionei o .mdl]**.
- **Não é seguido pela arma de script** (continua do grunt): cadência (eventos de animação),
  pente (`GRUNT_CLIP_SIZE` 36) e dispersão (cone 10° com falloff RTN).
- **Loot:** hoje a munição largada segue a arma **do jogador** que matou
  (`HGrunt_AmmoClassnameForKiller`, `hgrunt.cpp:250`). Com `weapon_script`, pode largar a
  munição **do próprio inimigo** (estilo Tarkov); decisão de design.
- **Penetração:** a tabela por munição passa a valer também para tiro de inimigo, resolvendo a
  limitação de o hgrunt atirar sempre `BULLET_MONSTER_MP5`.

### Penetração (consequência da classe única)
Com uma classe só, a comparação munição × colete vira um **limiar fixo**. A variedade vem da
**munição**: cada tipo tem `penetration` no `ammodesc.txt` (campo opcional).
- **DECIDIDO:** a placa **nunca absorve 100%**.
  - `penetration` abaixo do limiar (tiro fraco): a placa absorve **85%** do dano.
  - `penetration` no limiar ou acima (tiro forte): a placa absorve **35%** do dano.
  - Em ambos os casos a placa perde durabilidade pela parte absorvida.
  - Os dois percentuais são **estimativa de balanceamento, sem teste em jogo**: devem ser
    cvars (`rtn_armor_absorb_weak`, `rtn_armor_absorb_strong`) para ajuste sem recompilar.
  - Com esses valores, o dano que chega ao jogador no tronco é 15% (fraco) ou 65% (forte).
- Só `HITGROUP_CHEST`/`HITGROUP_STOMACH` contam; cabeça e membros ignoram o colete.
- O campo `armor_class` continua existindo no código (valor único hoje) para permitir classes
  no futuro sem refazer o sistema.

### Implementação do jogador (feita na branch; compila, NÃO testada em jogo)
Decididas com o dono: placa de **20 pontos**, nasce com **2**, teto **4**, **sem capacete** (cabeça continua sem proteção), HUD mostra o número de placas (vermelho em 0).
- **Estado:** pontos de placa em `pev->armorvalue` (já salvo no save); placas = `ceil(pontos / plate_hp)`. Não há flag separada de "colete equipado": o jogador sempre tem o colete, e 0 pontos = 0% de proteção. Quando os inimigos ganharem colete, a flag entra no monstro.
- **Absorção:** `RTN_ArmorAbsorb()` (`weapons.cpp`, reutilizável pelo monstro) chamada no `CBasePlayer::TakeDamage`, só para `DMG_BULLET` com `m_LastHitGroup` = tronco/estômago; depois zera o hitgroup (evita valor velho). Explosão, queda, cabeça e membros ignoram a placa. A regra antiga (`ARMOR_RATIO/BONUS`) saiu.
- **ATUALIZAÇÃO — `Penetration` por munição:** campo novo em `ammodesc.txt` (1 fraco, 2 médio, 3 forte; forte = `>= rtn_armor_pen_threshold`, padrão 2). Tabela (julgamento de balanceamento, não dado medido): 9mm 1, aps 1, mp5 1, tt33 2 (7.62x25, alta penetração para pistola), 5.45 2, 5.56 2, rpk 2 (calibre não confirmado), 7.62 3, 9x39 3 (projetada p/ perfurar colete). Munição sem o campo (buckshot etc.) cai no proxy de dano abaixo. O hgrunt informa a munição via `g_pszRTNShotAmmo`; para o jogador vem da arma ativa.
- **Forte × fraco:** `g_bRTNShotStrong` é marcado em `RTN_ResolveBulletImpact` e lido no `TraceAttack`. **Desvio do combinado:** ainda NÃO existe o campo `penetration` por munição; uso o dano do tiro como proxy (`rtn_armor_strong_damage`, padrão 11 → ≥ 11 é forte; sem dano explícito: 12mm e .357 são fortes). Tiro de várias balas num frame (escopeta) usa o hitgroup/força do último.
- **Cvars (servidor):** `rtn_armor_plate_hp` 20, `rtn_armor_absorb_weak` 0.85, `rtn_armor_absorb_strong` 0.35, `rtn_armor_strong_damage` 11, `rtn_armor_start_plates` 2, `rtn_armor_max_plates` 4.
- **Itens:** novo `item_armorplate` (`w_armour.mdl`, +1 placa, não pega com colete cheio); `item_battery` agora recarrega **só a bateria do NVG** (+50, exige ter o NVG; modelo `w_battery.mdl`). hgrunt larga `item_armorplate` onde largava `item_battery`. `primext.fgd` atualizado. Mapas antigos com `item_battery` passam a dar energia (trocar no editor).
- **HUD:** `gmsgBattery` leva `(placas << 8) | %`; o cliente decodifica (`client/battery.cpp`), a barra azul continua em %, e o número de placas aparece ao lado.
- **Compatibilidade aplicada:** `func_recharge` agora recarrega até o teto de placas (`max_plates × plate_hp`, não mais 100); `func_breakable` (spawn 1) e world item tipo 44 criam `item_armorplate`. **Pendente:** campo de penetração já feito (ver acima); som/efeito de impacto na placa; colete nos inimigos.

### Decisões de implementação (o que o código exige)
1. **O colete NÃO usa `WEAPON_SUIT`.** O suit HEV do HL hoje libera lanterna
   (`player.cpp:3947`), geiger (`player.cpp:2646`), atualizações de voz do traje
   (`player.cpp:2584`) e a coleta de bateria. Usar o mesmo flag para o colete acoplaria tudo
   isso. Proposta: campos novos no `CBasePlayer` — flag de colete equipado e contagem de
   placas — com `DEFINE_FIELD` (save/load). O `WEAPON_SUIT` segue dando lanterna, geiger e voz.
2. **Hoje o cálculo de armadura está em `CBasePlayer::TakeDamage`** (`player.cpp:396`), com
   taxa fixa (`ARMOR_RATIO 0.2`, `ARMOR_BONUS 0.5`) e **sem saber hitgroup nem munição**.
   O hitgroup é conhecido em `TraceAttack`, e `TraceAttack` não recebe o tipo de munição.
   Caminho: em `RTN_ResolveBulletImpact()` (`weapons.cpp`) registrar a penetração do tiro em
   variável global antes de chamar `TraceAttack` e limpar depois; o `TraceAttack` do jogador
   guarda o hitgroup atingido; o `TakeDamage` consome os dois. **Verificado:**
   `CBasePlayer::TraceAttack` já grava `m_LastHitGroup = ptr->iHitgroup` (`player.cpp:313`),
   e o campo é `DEFINE_FIELD` (`monsters.cpp:72`). Cuidado: em dano que não vem de tiro
   (explosão, queda) o valor fica **velho**; só usá-lo quando o dano for `DMG_BULLET`.
3. **HUD:** a mensagem `gmsgBattery` hoje manda `armorvalue` (`player.cpp:4720`) e o cliente
   tem os sprites `rtn_hud_armor_*` (`hud_status.cpp`). Reaproveitar enviando o número de
   placas; o desenho discreto é ajuste no cliente (`client/battery.cpp`).
4. **Compatibilidade com mapas.** `item_battery` hoje **é** o pickup de armadura (usa
   `w_armour.mdl`, `item_battery.cpp`). Mapas que já usam `item_battery` como armadura vão
   passar a dar energia. Os `.bsp` do projeto não estão neste repo; é preciso listar os mapas
   afetados e trocar para `item_armorplate` no editor. Atualizar também `primext.fgd`
   (`primext.fgd:2988` descreve `item_battery` como "HEV battery" com o modelo `w_armour.mdl`).
5. **Energia:** `item_battery` precisa de código novo para recarregar `m_iNVGBattery`
   (hoje o NVG tem bateria própria, 0..100, publicada por `gmsgNVG`); a bateria da lanterna
   fica a definir.

### Arte necessária
Modelo de colete (se o colete também for pickup no mundo) e ícone de HUD de placa. A placa
em si já tem modelo (`w_armour.mdl`).

## Inventário do sistema de armadura que JÁ EXISTE (auditado)

**Conclusão: já há um sistema de armadura completo — é o HEV do HL1, com acréscimos do RTN.**
Não é sistema de colete; é um único valor `pev->armorvalue` (0..100) que absorve 80% do dano.
Tudo o que lê ou escreve esse valor precisa ser decidido antes de mexer, senão dois sistemas
convivem e se atrapalham.

| Ponto | Onde | O que faz hoje |
|---|---|---|
| Valor | `pev->armorvalue` (`progdefs.h`); `armortype` existe e **não é usado** | 0..100 (`MAX_NORMAL_BATTERY`), salvo em save (`saverestore.cpp:117`) |
| Spawn | `CBasePlayer::Spawn` (`player.cpp:3160`) | nasce com 0 |
| Absorção | `CBasePlayer::TakeDamage` (`player.cpp:353-415`) | 80% do dano vai para o valor (custo ×0,5); explosão em multiplayer gasta o dobro; queda e afogamento não são absorvidos. **Vale para qualquer tipo de dano, não só tiro.** |
| Pickup | `item_battery` (`item_battery.cpp`) | soma `sk_battery`; **exige `WEAPON_SUIT`**; modelo `w_armour.mdl` |
| Valor do pickup | `sk_battery1/2/3` (`game.cpp:443`, default **0**) | **não há `skill.cfg` no repo**: se o seu não definir, o pickup dá 0 |
| Carregador de parede | `func_recharge` (`func_recharge.cpp:118`) | +1 por 0,1 s até 100, gasta `sk_suitcharger` |
| Virtual de base | `CBaseEntity::TakeArmor` (`cbase.cpp:1189`) | declarada, **ninguém chama** |
| Loot | `hgrunt.cpp:319` (`HGRUNT_LOOT_BATTERY`) | larga `item_battery` |
| Caixa quebrável | `func_break.cpp:34` (índice 1) | lista **só de acréscimo** ("add more items to the bottom"); índice 1 = `item_battery` |
| `world_items` | `items.cpp:57` (tipo 44) | cria `item_battery` |
| `impulse 101` | `scripts/weapons/impulse101.txt` | dá `item_suit` e `item_battery` |
| Mapa | `primext.fgd:2988` | `item_battery` descrito como "HEV battery" |
| HUD novo | `hud_status.cpp:146-254` | barra azul de armadura: preenchimento = `iBat/100`; sprites `rtn_hud_armor_*` |
| HUD clássico | `battery.cpp` | oculto quando `rtn_hud_style >= 1`; exige `WEAPON_SUIT` |
| Mensagem | `gmsgBattery` (`player.cpp:4720`) | manda `armorvalue` como short |
| Outros leitores | `stats.cpp:124` (vida + armadura×2), `player.cpp:1698` (status bar de alvo) | leem o valor |
| Usos alheios | `env_render.cpp:120`, `trigger_bounce.cpp:33` | reusam `pev->armorvalue` como campo genérico de **outras** entidades; não conflitam com o jogador |
| Monstros | `combat.cpp:884` | sem armadura (`//!!!LATER`); `agrunt`/`baseturret` só têm efeito de ricochete |

### Histórico recente relevante
- A lanterna virou **infinita** e o NVG **não regenera mais sozinho** (`ba84950`): o NVG só
  recarrega pegando `item_nvgoggles` (`GiveNVG()` → 100). Ou seja, **já existe demanda por um
  item de energia do NVG**, e o `item_battery` como energia resolve isso.
- `item_nvgoggles` usa `w_battery.mdl` como placeholder (`item_nvgoggles.cpp:12`); `w_battery.mdl`
  foi adicionado junto com um novo `w_armour.mdl` (`beedf69`).

### Regras para não gerar conflito (contrato proposto)
1. **Uma fonte de verdade.** Reaproveitar `pev->armorvalue` como "carga do colete" mantém HUD,
   save, status bar e `stats.cpp` funcionando sem mexer. Uma placa vale `PLATE_POINTS` (ex.: 25);
   colete com 4 placas = 100 = teto atual.
2. **Colete equipado é um flag separado** (não `WEAPON_SUIT`). Sem colete, `armorvalue`
   é ignorado na absorção.
3. **DECIDIDO: só tiro conta.** Apenas `DMG_BULLET` passa pela absorção do colete (hitgroup +
   penetração). Explosão, corte, queda e demais tipos **não** são absorvidos. Consequência:
   o ramo `armorvalue` do `CBasePlayer::TakeDamage` (`player.cpp:395-415`) deixa de valer para
   tipos que não sejam tiro.
4. **`item_battery` deixa de mexer em `armorvalue`.** Passa a recarregar `m_iNVGBattery`.
   `item_armorplate` assume o papel antigo (com `w_armour.mdl`).
5. **Migração dos pontos da tabela**: loot do hgrunt, `func_recharge`, `world_items` tipo 44,
   `impulse101.txt`, `primext.fgd`, HUD clássico (`battery.cpp`). Caixa quebrável: **acrescentar**
   `item_armorplate` ao final da lista, sem mexer no índice 1.

### Decisões tomadas
- **`func_recharge` não é usado no mod** (é o carregador de parede do HL). Sem migração. Como o
  código dele soma em `armorvalue`, e o colete vai reaproveitar esse valor, **desativá-lo no
  código** (ou removê-lo) evita que alguém o coloque num mapa por engano e gere placas.
- **Só tiro conta** (ver regra 3).

### Pendências
- **`skill.cfg` (RESOLVIDO):** o jogo executa `skill.cfg` no início (`game.cpp:1022`); o arquivo
  não está no repo. Conferido no console do jogo: `sk_battery1 = 15`, `sk_battery2 = 15`,
  `sk_battery3 = 10` — são os valores do Half-Life original. Logo o `item_battery` atual **funciona**
  e dá 15/15/10 pontos de armadura por pickup.
- **Mapas (RESOLVIDO):** nenhum mapa usa `item_battery`. Não há migração de mapa. As únicas
  referências são de **código/config**: `hgrunt.cpp:319`, `items.cpp:57` (`world_items` tipo 44),
  `impulse101.txt`, `func_break.cpp:34`, `primext.fgd:2988`.
- **Valor de recarga do NVG:** `item_battery` como energia precisa de valor próprio (o `sk_battery`
  de 15 é pouco para uma escala 0..100 do NVG). Definir cvar/skill novo (ex.: `sk_nvg_battery`).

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

### Decisões fechadas — patrulha e flanco (rodada atual; nada implementado)

- **Patrulha liderada em formação CUNHA** (V invertido, ponta à frente): os membros seguem o líder.
- **Só patrulha quem o mapper marcar com flag** (nova, no líder; ver pendências).
- **Flanco em TODOS os skills.**
- **Flanco telegrafado por rádio** (fala de carga/flanco).
- Estado do código (auditado): squad só existe em combate; fora dele cada grunt vaga sozinho
  (`WanderRandomly`, coleira 750 ao redor do próprio posto); vagas de engajamento (2) e granada (2)
  em `squadmonster.h`; sem schedule de flanco (o mais próximo é `SCHED_GRUNT_ESTABLISH_LINE_OF_FIRE`).
- **Rota da patrulha:** o líder segue os `path_corner` do mapper (`target`, mecanismo existente
  `SCHED_IDLE_WALK`); sem `target`, sorteia node perto do posto (`WanderRandomly`). **Flag nova só no
  líder**; squad formado por `netname` (líder marcado com `SF_SQUADMONSTER_LEADER`). Membros de squad
  em patrulha NÃO usam `WanderRandomly`.
- **Cunha:** orientação = direção de movimento do líder. Vagas (unidades; calibrar em jogo): atrás 120 /
  lado 100 (vagas 1 e 2), atrás 240 / lado 200 (vagas 3 e 4). Pontos validados por trace no chão e no
  grafo; inválido → node válido mais próximo; corredor estreito vira coluna. Recalcula ~1 s; corre se a
  mais de 250 do ponto. Líder parado → cada um olha para fora no seu setor.
- **Som suspeito:** squad inteiro para em cunha ~6 s virado para o som, depois retoma. **Fim do
  combate:** volta ao `path_corner` mais próximo e retoma a patrulha.
- **Coleira em combate:** raio 1200–1500 em volta do líder (hoje 750 por posto).
- **Flanco:** 1 flanqueador por vez, 1 cobrindo; rádio no início (fala `HG_CHARGE`).
- **Promoção de líder (só grunts, por flag; hoje a morte do líder DISSOLVE o squad,
  `SquadRemove`):** o próximo membro assume. Cada grunt mantém o próprio combate (`m_hEnemy`,
  schedule), então continua engajando. Transferir o que mora no líder: máscara de vagas
  (`m_afSquadSlots`), lista de membros, `m_vecEnemyLKP`, `m_fEnemyEluded`, visual de líder
  (bodygroup 1 / skin 0, hack em `StartMonster`), flag de patrulha e `path_corner` atual. O tratamento
  de "novo inimigo" do líder só roda no próximo contato.
- **"Matilha" já existente (auditado):** só o `AlertSound` do cerberus (`e35bf26`): latido + som de
  combate raio 512; ele NÃO é squad. Houndeye e agrunt são `CSquadMonster` clássicos (vagas; bônus de
  dano do houndeye). Sem nenhuma formação no código; `aflock.cpp` (bando de aves) é referência possível
  de "seguir líder" **[não lido]**.
- **Ainda a confirmar:** pacote de sons tem `HG_CHARGE`? (`sentences.txt` não está no repo); qual bit
  de spawnflag usar (próximo livre parece 65536, não verificado contra a classe base).
- **Ordem:** `rtn_ai_debug` → patrulha em cunha → flanco. Só implementar com tudo fechado.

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

### Decisões (rodada atual)

- **Hora do dia / sol dinâmico: FORA DO ESCOPO (decisão do dono do projeto).** O sol em tempo real
  existe (ver seção abaixo) mas custa caro demais. Medido em jogo pelo dono: **60 FPS com
  `r_sun_allowed 0`, 10 FPS com `1`, 18–20 FPS com o sol ligado e as sombras do sol desligadas**
  (`gl_sun_shadows 0` — leitura da mensagem do dono; confirmar). Sombra explica só parte da queda.
  **[inferência, não medido]** o resto é a luz direcional cobrindo o mapa todo (passe extra no
  mundo e no capim). Não construir a ponte `env_time` → `r_sun_daytime`.
- **Alternativa barata registrada (não implementada):** o Diffusion (`Aynekko/Diffusion`, lido em
  jan/2027) não faz dia/noite real: guarda um fator `tr.sunlightscale` (vindo de `worldspawn.fuser1`
  por `TE_SUNLIGHT_SCALE`, entidade `env_sunlight_scale` acionada pelo mapper) e multiplica o
  lightstyle do sol baked em `R_AnimateLight` (`client/render/r_light.cpp:579`), com o mesmo fator
  nos modelos (`r_studio.cpp:4256`). Custo de FPS ~0; sombra fica fixa. No RTN o equivalente seria
  escalar `LS_SKY` (0x14). **Diferença:** o Diffusion tem `LS_SUN` 0x14 + `LS_SKY` 0x15 (opção
  `-skystyle 21` do compilador); o RTN só tem `LS_SKY` 0x14. Não sabemos se os mapas do RTN usam esse
  estilo.
- **Estados de clima (`env_weather`): adiado.** Dono: "vai ser bem complexo". O que existe hoje:
  chuva/neve (`r_weather.cpp`, `env_rain`/`env_rainmodify` com vento X/Y), fog com forma
  (`gl_fog_*`), nuvens animadas (`gl_sky_clouds*`), `env_postfx_controller`, `env_time` (só dispara
  alvos; **nenhum consumidor** da hora). Falta um controlador que una tudo.
- **Vento da grama: continua como item pequeno e independente** (abaixo).

### Itens

- **Vento paramétrico na grama:** novo uniform (direção + força + rajada) em vez do
  `sin/cos` fixo (`scene_grass_vp.glsl`: `position.x += sin(position.z + u_RealTime*0.5)`, só vértices
  1 e 2, só a menos de `GRASS_ANIM_DIST` 512). Fonte: cvar/entidade de mapa, opcionalmente ligado ao
  `windX/windY` da chuva (`r_weather.cpp`, hoje **não** ligado à grama). Mudança pequena e contida
  (`scene_grass_vp.glsl`, `gl_grass.cpp`, `gl_shader.cpp/.h`). **Não iniciado.**
- **Clima:** variação de fog/nuvens/céu por parâmetro (ver CLAUDE.md: não é dia/noite real).
- **Áudio por ambiente:** avaliar o DSP/`room_type` que o engine já tem **[inferência: não
  verificado o que o mod usa hoje]**.

### Lanterna (jogador e grunt) — IMPLEMENTADO, NA `master`, compila, NÃO testado em jogo

Commit `037fb76` (só sintaxe checada com `g++ -fsyntax-only`; build completo pelo
`nightly-builds.yml`, ver abaixo).

- **Jogador** (`client/render/gl_scene.cpp`, `R_SetupPlayerFlashlight`): antes cone 35°, +até 30° perto
  de parede, intensidade 1.4, alcance 700, tudo fixo. Agora cvars `FCVAR_ARCHIVE`:
  `rtn_flashlight_fov` (padrão **60**), `rtn_flashlight_fov_close` (**30**),
  `rtn_flashlight_intensity` (**5.5**) — valores calibrados em jogo pelo dono (eram 50 / 2.2 no 1º commit). Para o comportamento antigo: 35 / 30 / 1.4. FOV total
  limitado a 120°. Só vale para o jogador local; alcance não mudou.
- **Grunt** (`server/monsters/hgrunt.cpp`, `InitFlashlight`): era `CBaseEntity::Create("env_dynlight")`,
  que roda o `Spawn()` da luz **antes** dos campos serem setados → `scale` 0 = **omni**, e
  `renderamt` 200 entrava depois da divisão por 8 → **raio 1600 no cliente, com sombra, por grunt**.
  Agora: `CreateEntityByName`, campos setados antes do `DispatchSpawn`, **spot** de 38°, alcance 700,
  brilho 2.2, `SF_DYNLIGHT_NOSHADOW` (sem sombra, barato), flare; `MOVETYPE_FOLLOW` no grunt (o cliente
  posiciona a cada frame, à altura dos olhos, apontando para onde o grunt olha — caminho
  `cl_env_dynlight.cpp`). Constantes no topo de `InitFlashlight`.
  **[inferência, a confirmar em jogo]:** direção só no plano horizontal (sem inclinação).
- **Morte:** `RemoveFlashlight()` (`Killed`) agora também remove o ponto auxiliar de PVS do spot
  (`pev->enemy`, `info_target` que não some junto com a luz), marca `EF_NODRAW` e remove. Rede de
  segurança em `lights.cpp`: flag interna `SF_DYNLIGHT_DIEWITHOWNER` (16, não exposta no FGD) faz a
  luz se remover no `PVSThink` se o dono morrer/sumir. **A causa de a luz ficar flutuando antes NÃO
  foi identificada** (o `Killed` já tentava removê-la desde 2026-09-25); a correção é defensiva.
- **Testar:** feixe do grunt aponta certo? luz some em tiro, granada e explosão? 2.2 é bom?

## Hora do dia e sombras dinâmicas (AUDITADO — o renderer JÁ tem isso)

**Correção importante:** o CLAUDE.md afirma que "ciclo de dia/noite real NÃO existe". Isso está
**desatualizado**: o renderer do PrimeXT (`client/render/gl_backend.cpp:221-343`) já implementa
um **sol em tempo real dirigido por hora**, desligado por padrão.

| Peça | Onde / como |
|---|---|
| Liga | `r_sun_allowed 1` (padrão **0**, e não está no `rtn.cfg`) |
| Hora | `r_sun_daytime` (0..24; padrão 12; `FCVAR_CLIENTDLL`) |
| Posição do sol | calculada por hora (`gl_backend.cpp:297-310`); eixo de órbita **fixo** no código **[inferência: sem ajuste por mapa]** |
| Cor/intensidade | `GL_ComputeSunParams`: avermelha perto do horizonte; ambiente cai a ~0,0025 à noite |
| Sombra | `LIGHT_DIRECTIONAL` com **PSSM** (cascatas): `gl_sun_shadows`, `r_pssm_split_weight`, `gl_shadowmap_size` (1024). Sem sombra de sol com o sol abaixo do horizonte (`gl_shadows.cpp:666`) |
| Sol "baked" | o compilador grava a `light_environment` no lightstyle `LS_SKY` (0x14, `common/bspfile.h:64`); com o sol em tempo real ligado o renderer **descarta** esse estilo (`R_UseSkyLightstyle`, `gl_dlight.cpp:167`) e põe o sol dinâmico no lugar |
| Requisito | o mundo precisa ter skybox (`WORLD_HAS_SKYBOX`) |
| Também já existe | sombras de luzes spot/omni (shadowmaps) e da lanterna |

**Teste em jogo (1º resultado):** `r_sun_allowed 1` deixou o capim **preto** e o console cheio de
`light_grass not compiled`. Causa-raiz (verificada no código): `game_dir/glsl/shadow_proj.h`, ramo PCF
(usado quando o shader não pede `SHADOW_VOGEL_DISK`, caso do `light_grass`), tinha `vec2(-1.0, 1.0, 0.0)`
(3 argumentos num vec2) e `texture(...).;` → erro de compilação do GLSL. Corrigido (`vec3`, sem `.`);
**não validado em GPU**. Os `unhandled uniform u_Smoothness/u_TexOffset` de `light_bmodel` são
consequência: o bind falha e os uniforms do grass são aplicados no shader anterior.
Também: o céu pintado não muda e o sol **não é desenhado** (só ilumina); sem disco de sol e sem troca
de skybox por hora, a percepção é de "nada aconteceu".

**O que falta (a "ponte"):** nada no código ou no `rtn.cfg` escreve `r_sun_daytime`. O relógio do
mapa (`env_time`, `GLOBAL_TIME`) existe só no servidor e só dispara alvos. Ligar os dois é:
servidor envia a hora (mensagem de usuário, ex. a cada minuto de jogo) → cliente grava em
`r_sun_daytime`. Teste manual imediato: `r_sun_allowed 1` e `r_sun_daytime 18` no console.

**Limites (inferência, a confirmar em jogo):**
- O sol direto vira dinâmico; a **luz indireta** (bounce, luzes internas) continua baked.
- O mapa precisa ter sido compilado com a `light_environment` em `LS_SKY`.
- O skybox pintado é estático (6 faces): precisa de troca por hora ou tint; o fog do `worldspawn` também é fixo.
- Com o sol ligado, o código imprime "Day Time / Sun Ambient / Ambient Factor" na tela
  (`Con_NPrintf`, `gl_backend.cpp:314-316`): deve ir para trás de cvar de debug.
- À noite o ambiente fica quase preto: combina com NVG e lanterna, mas exige ajuste de exposição.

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
5. Colete, placas (`item_armorplate`) e `item_battery` como energia
6. Diretor de spawn
7. Vento paramétrico da grama; avaliação de LOD de árvores após medir FPS
   (hora do dia/sol dinâmico descartado por custo; clima por estados adiado)

Tamanho (estimativa, não medição): 1, 2 e 7 pequenos; 3, 5 médios; 4 e 6 médios a grandes.

## Lanterna do grunt — estado atual (calibrado em jogo pelo dono)
- Feixe spot: cone 60°, alcance 900, brilho nominal 11.0 (o cliente multiplica por ~0,47). Fica presa ao grunt por `MOVETYPE_FOLLOW`; o cliente (`cl_env_dynlight.cpp`, flag `CF_GUNLIGHT`) desloca/inclina por cvar. **Padrões do dono:** `rtn_grunt_light_pitch 0`, `rtn_grunt_light_up 10`, `rtn_grunt_light_fwd 20` (salvos com `FCVAR_ARCHIVE`).
- **Luz de preenchimento:** segunda `env_dynlight` omni (raio 220, brilho nominal 3.0, sem sombra) presa ao grunt, para o corpo dele não ficar no escuro total. Só existe se a lanterna nasce ligada; some junto com o feixe na morte (`RemoveFlashlight`). Valores iniciais, a calibrar em jogo.
- Teste em jogo (build `53222973530`): a luz some na morte (log `RemoveFlashlight`); o corpo do grunt ficava escuro, o que motivou o preenchimento.
