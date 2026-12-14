# ROBLOX Xbox One (2019 Edition) - PSP Homebrew Source Pack

Este pacote contem o codigo-fonte em C (`PSPSDK` + `PSP GU/GUM`) pronto para compilar o `EBOOT.PBP` para **PSP / PPSSPP**, reproduzindo o visual e os modos do projeto:
- Tela inicial estilo 2019 ("PRESS X OR ANY BUTTON TO BEGIN") sobre cenario 3D.
- Dashboard estilo Xbox One (2019) com avatar R6 customizavel (Noob, Hero, Ninja, Cyber) e 4 modos:
  1. **Natural Disaster** (ilha, torre e desastres rotativos como Tsunami)
  2. **Caixas (Box Map)** (caixas gigantes no mapa)
  3. **Mega Obby** (percurso em escada colorido)
  4. **Speed Run 4** (velocidade alta)
- Movimentacao pelo **analogico do PSP**, pulo no **X**, reset ("Oof!") no **Quadrado**, camera no **D-Pad** e retorno ao menu no **Circulo**.

## Como compilar o EBOOT.PBP

### Opcao 1: Linux / WSL / PSPSDK instalado
```bash
make
```
Isso gerara `EBOOT.PBP` na pasta do projeto. Copie a pasta `ROBLOX2019` contendo o `EBOOT.PBP` para `/PSP/GAME/ROBLOX2019/EBOOT.PBP` no Memory Stick do PSP ou abra o `EBOOT.PBP` no **PPSSPP**.

### Opcao 2: GitHub Actions (direto pelo celular ou navegador)
Crie um repositorio no GitHub com estes arquivos e adicione um workflow usando o container `pspdev/pspdev` executando `make` para baixar o `EBOOT.PBP` compilado nos Artifacts.
