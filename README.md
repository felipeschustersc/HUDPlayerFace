# HUDPlayerFace

**Português** | [English](README.en.md)

Retrato 3D do próprio personagem no HUD para **aCis 409** (Lineage II Interlude).

O `PlayerFace.dll` desenha o seu personagem, ao vivo e em 3D, dentro de um losango na tela, no estilo da janela de status da interface Garden: fundo e moldura em losango, plaquinha com o level embaixo. Aparece tudo o que o personagem usa (armadura, arma, chapéu, acessórios, cabelo), com o enquadramento no rosto.

É só cliente:

| Parte | O que faz |
|---|---|
| **Cliente** (`client/PlayerFace.dll`) | Desenha o retrato, o level e cuida do clique e do arrasto. |

Não precisa mexer no servidor, no `interface.u` nem em nenhum `.dat` ou `.utx`: as imagens ficam dentro da DLL.

---

## Recursos

- **Postura fixa:** o retrato aprende a animação de espera normal (`wait`) quando o personagem fica parado por 1 segundo, e continua mostrando essa postura enquanto ele corre, luta, senta ou apanha. A postura de combate (`AtkWait`) fica de fora, a cabeça não vira para o alvo e o tranco do dano não aparece no retrato. No mundo, o personagem continua fazendo tudo isso normalmente.
- **Luz fixa:** o rosto não muda de cor conforme as luzes do lugar onde o personagem está. A cor, a intensidade e a direção da luz são configuráveis.
- **Level** embaixo do losango, com os dígitos da interface Garden.
- **Clique** no losango seleciona o próprio personagem como alvo, como o clique na janela de status. O clique não passa para o terreno: o personagem não anda.
- **Arrastar** com o botão esquerdo move o losango; a posição é salva no `PlayerFace.ini`.
- **Configuração ao vivo:** o `PlayerFace.ini` é relido a cada segundo, então dá para ajustar câmera, luz e posição com o jogo aberto.

---

## Como funciona

- O `UInteractionMaster::MasterProcessPostRender` desenha a interface do jogo depois do mundo. A DLL desenha o retrato logo antes dele: por cima do mundo, por baixo das janelas.
- O personagem é desenhado por um segundo nó de cena (`FActorSceneNode`), com a própria câmera, num viewport do tamanho do losango. O losango é recortado pelo depth buffer: a área fora dele fica com profundidade 0, e o mundo continua visível ali.
- Só durante o desenho do retrato:
  - o canal de animação é trocado pela pose de espera aprendida, e os canais misturados por cima ficam de fora;
  - os controladores de osso (`SetBoneDirection`, que vira a cabeça para o alvo, e `SetBoneRotation`/`SetBoneLocation`) ficam de fora;
  - a flag de dano lida pelo `APawn::SpineRotation` fica desligada.
  Logo depois tudo volta como estava, e a pose do mundo é recalculada.
- Com skinning na CPU (o padrão deste cliente), a DLL pede ao pool de vértices que refaça o skinning do retrato, senão ele repetiria os vértices da animação do mundo.
- A luz do retrato é uma luz direcional criada pela DLL (como no visualizador de meshes do editor), e a luz ambiente passa pelo `SetAmbientLight` do render interface.
- O level vem do `UNetworkHandler::GetUser`. O clique chama a mesma função do `nwindow.dll` que o `RequestSelfTarget` da interface usa.
- O mouse é lido pela janela do jogo (subclass) e pelo `UWindowsViewport::CauseInputEvent`, por onde passa o DirectInput. Um clique no losango é engolido até o botão ser solto.
- A DLL é carregada pelo `l2.exe` pela tabela de imports. Fora essa entrada de import no `l2.exe`, nenhum arquivo do jogo é alterado.

---

## Requisitos

- Cliente Interlude do aCis 409, com o `Engine.dll` / `Core.dll` comuns.
- Windows 10/11 (a DLL usa o Universal C Runtime, que também existe no Windows 7/8 atualizado).

---

## Instalação

1. Copie `client/PlayerFace.dll` e `client/PlayerFace.ini` para a pasta `system` do cliente.
2. Adicione a DLL na tabela de imports do `l2.exe`, para o jogo carregá-la ao abrir (precisa de Python 3 e `pip install pefile`):

   ```
   py -3 dll\tools\add_import.py "C:\caminho\do\cliente\system\l2.exe"
   ```

   - O script guarda uma cópia como `l2.exe.bak`.
   - Não muda nada se o import já existir.
   - Funciona também num `l2.exe` que já importa o `ArmorGlow.dll` e o `RankIcons.dll`.
   - No `l2.exe` original, cuja última seção (`.rsrc`) é só leitura, o script cria uma seção nova (`.rimp`) para a tabela de imports.
   - Distribua o `l2.exe` alterado para os seus jogadores, junto com a DLL: sem ela, o jogo não abre.

Também dá para carregar o `PlayerFace.dll` com qualquer loader de DLL que o seu cliente já tenha. Nenhuma função precisa ser chamada; basta a DLL ser carregada.

---

## Configuração

### `system/PlayerFace.ini`

O jogo relê o arquivo a cada segundo. As cores são `0xAARRGGBB`.

**Posição e câmera**

| Chave | Significado |
|---|---|
| `Enabled` | `0` desliga o retrato neste cliente. |
| `PosX`, `PosY` | Posição na tela, em pixels. Negativo conta a partir da borda direita / de baixo. Arrastar o losango grava aqui. |
| `Size` | Tamanho do retrato, em pixels. |
| `FOV` | Campo de visão em graus: menor = mais perto. |
| `Distance` | Distância da câmera à frente do rosto. |
| `CamZ`, `Pitch` | Altura da câmera em relação ao rosto e inclinação em graus (`Pitch` > 0 olha para cima). Câmera mais baixa olhando para cima mostra o rosto por baixo da aba de chapéus. Ajuste os dois juntos: `Pitch` ≈ arctan(−`CamZ` ÷ `Distance`). Padrão `CamZ=-6`, `Pitch=11`. |
| `SideOffset`, `YawOffset` | Câmera deslocada para o lado (> 0 = esquerda do personagem) e girada em volta do rosto, para uma vista de 3/4. |
| `HeadBone`, `FaceZ` | `1` = mira no osso da cabeça; `FaceZ` sobe o ponto mirado. |
| `HeadBoneName`, `HeadZ` | Osso usado se o do personagem não for encontrado; sem osso, a altura do rosto acima do centro do personagem. |
| `AspectFix` | `1` = projeção com a proporção do próprio retrato (`0` = a da tela, esticada). |
| `ClearZ` | `1` = limpa a profundidade dentro do retrato antes de desenhar (sempre feito no losango). |

**Postura**

| Chave | Significado |
|---|---|
| `Pose` | `1` = mostra a pose de espera em vez da animação ao vivo. |
| `PoseMatch`, `PoseExclude` | A pose é aprendida numa animação cujo nome contém uma palavra de `PoseMatch` e nenhuma de `PoseExclude` (listas separadas por vírgula). Padrão `wait` e `sit,atk`. |
| `HeadForward` | `1` = a cabeça olha sempre para a frente (não vira para o alvo). |
| `FixedPosture` | `1` = sem o tranco do dano e sem os ajustes de osso do pé e de scripts. |

**Luz**

| Chave | Significado |
|---|---|
| `PortraitLight` | `1` = luz fixa do retrato, `0` = as luzes do lugar onde o personagem está. |
| `Ambient`, `LightColor` | Cor da luz ambiente e da luz direcional. |
| `LightBrightness` | Intensidade da luz direcional. |
| `LightYaw`, `LightPitch` | Direção da luz em graus: em volta do rosto, a partir da câmera, e de cima. |

**Visual**

| Chave | Significado |
|---|---|
| `Shape` | `0` = quadrado, `1` = losango. |
| `SkinImage`, `LevelImage`, `DigitsImage` | Imagens do fundo/moldura, da plaquinha do level e dos dígitos 0-9. Vazio = imagem embutida na DLL; um arquivo PNG/BMP na pasta `system` substitui a imagem; `none` = sem imagem (desenhado pela DLL). |
| `SkinX`, `SkinY`, `SkinRadius`, `SkinBorder` | Losango da `SkinImage`: centro, meia diagonal e largura da borda, em pixels da imagem. A imagem é escalada para o losango preencher o retrato. |
| `LevelImageX`, `LevelImageY` | Canto superior esquerdo da `LevelImage`, em pixels da `SkinImage`. |
| `DigitWidth`, `DigitHeight`, `DigitAdvance` | Tamanho de um dígito na `DigitsImage` e distância entre dois dígitos. |
| `DigitsX`, `DigitsY` | Centro e topo dos dígitos, em pixels da `SkinImage`. |
| `DigitScale` | Tamanho dos dígitos, mantendo o centro no lugar (`1` = escala da `SkinImage`). Padrão `0.85`. |
| `ShowLevel` | `1` = mostra o level. |
| `Background`, `FrameWidth`, `FrameColor`, `FrameShade`, `FrameOutline` | Fundo e moldura desenhados, usados quando a `SkinImage` é `none`. |
| `LevelFormat`, `LevelFont`, `LevelFontSize`, `LevelColor`, `LevelOffsetY` | Texto do level desenhado com fonte do Windows, usado quando a `SkinImage` é `none`. |

**Outros**

| Chave | Significado |
|---|---|
| `Draggable` | `1` = o retrato pode ser arrastado com o botão esquerdo. O clique simples sempre seleciona o próprio personagem. |
| `Log` | `1` = grava `system/PlayerFace.log`. |

---

## Trocando as imagens

As imagens embutidas ficam em `dll/skin/`:

| Arquivo | Conteúdo |
|---|---|
| `SW_PawnBG.png` | Fundo e moldura do losango (87x92). |
| `SW_PawnLevel.png` | Plaquinha do level (79x40). |
| `levelDigits.png` | Dígitos 0-9 lado a lado, 12x16 cada. |

Para trocar sem compilar, coloque o PNG na pasta `system` e aponte a chave no ini (por exemplo `SkinImage=MeuFundo.png`). Para trocar o padrão, substitua o PNG em `dll/skin/` e compile a DLL de novo. Se o tamanho ou o desenho mudar, ajuste as posições (`SkinX`, `SkinRadius`, `DigitsX` etc.).

---

## Compilando a DLL

Precisa do [zig](https://ziglang.org) 0.16 ou mais novo (usado como compilador C para Windows 32 bits; as imagens são embutidas com o `#embed` do C23).

```
cd dll
build.bat                                   (só compila o dll\PlayerFace.dll)
build.bat "C:\caminho\do\cliente\system"    (compila e copia a DLL e o ini para lá)
```

Se o `zig` não estiver no `PATH`, defina a variável `ZIG` com o caminho completo do `zig.exe`.

| Caminho | Conteúdo |
|---|---|
| `src/main.c` | Entrada, `PlayerFace.ini`, log, hooks, retrato, postura, luz, imagens, mouse. |
| `skin/` | Imagens embutidas na DLL. |
| `tools/add_import.py` | Adiciona o `PlayerFace.dll` na tabela de imports do `l2.exe`. |
| `minhook/` | MinHook, usado nos hooks de funções. |

---

## Problemas comuns

Coloque `Log=1` no `PlayerFace.ini` e veja o `system/PlayerFace.log`:

| Linha no log | Significado |
|---|---|
| `ready` | Todos os hooks estão no lugar. |
| `game window: ...` | A janela do jogo foi encontrada (clique e arrasto). |
| `image built-in: WxH` / `image arquivo: WxH` | Uma imagem foi carregada. |
| `idle pose: ...` | A pose de espera foi aprendida. |
| `moved to X, Y` | A posição nova foi salva no ini. |
| `export not found: ...` / `hook of ... failed` / `skin pool function not found` | O cliente tem outra versão do `Engine.dll` / `Core.dll`. |
| `image not read: ...` | O arquivo da imagem não existe ou não é PNG/BMP. |
| `head bone not found ...` | O osso da cabeça não foi encontrado; o retrato usa `HeadZ`. |

Se o retrato não aparecer, confira:

- o `l2.exe` importa o `PlayerFace.dll`: com `Log=1`, o arquivo de log precisa existir;
- `Enabled=1` e a posição (`PosX`, `PosY`) dentro da tela;
- logo depois de entrar no jogo, o retrato mostra a animação ao vivo até o personagem ficar parado por 1 segundo fora de combate.

---

## Créditos

- Imagens da janela de status da interface Garden.
- [MinHook](https://github.com/TsudaKageyu/minhook), de Tsuda Kageyu (BSD 2-Clause, veja `dll/minhook/LICENSE.txt`). Alterado aqui para o `MH_EnableHook` percorrer só as threads do processo do jogo (`NtGetNextThread`), em vez de uma lista Toolhelp de todas as threads do sistema, que congelava o jogo por ~100 ms a cada hook.
- Veja também [ArmorGlow](https://github.com/felipeschustersc/ArmorGlow) e [RankIcons](https://github.com/felipeschustersc/RankIcons).
