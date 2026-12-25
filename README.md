# Perspicio Shell

Shell gráfica própria do **Perspicio OS** (versão 0.1.1): barra superior, dock, lançador de aplicativos e
uma sessão separada na tela de login. C++17, Qt 6, QML e Perspicio UI, com o KWin em Wayland como
gerenciador de janelas. Licença MIT.

![Área de trabalho](docs/imagens/area-de-trabalho.png)

## Instalar no Perspicio OS (Debian 13)

Precisa da Perspicio UI 0.1.4 (`qml6-module-perspicio-ui`), que vem do repositório APT oficial.

```sh
./build-deb.sh                                    # instala o necessário para compilar e gera o .deb
sudo apt install ../perspicio-shell_0.1.1_amd64.deb
```

Saia da sessão e, na tela de login, escolha **Perspicio Shell** na lista de sessões. O **Plasma continua
instalado, igual e como padrão**: para voltar a ele, saia e escolha Plasma.

Remover: `sudo apt remove perspicio-shell`. Faça isso a partir do Plasma. Sobra só
`~/.config/Perspicio/Shell.conf`, com os aplicativos fixados.

## Usar

- **Lançador:** botão no canto superior esquerdo ou tecla **Meta**. Digite para pesquisar (com ou sem
  acento), setas para escolher, Enter para abrir. Botão direito fixa na dock.
- **Dock:** só ícones; o nome aparece na dica, com o mouse parado. A bolinha branca marca os aplicativos abertos,
  inclusive minimizados, e fica vermelha quando um deles pede atenção. Clique abre, alterna entre as janelas do aplicativo e minimiza. Arraste para reordenar; botão
  direito para fixar, abrir outra janela ou fechar; botão do meio abre outra janela. Ela se esconde quando
  uma janela a cobre e volta quando o mouse encosta na borda de baixo.
- **Barra:** clique em cada indicador para abrir o painel e de novo para fechar. Rede, som e brilho só aparecem
  quando o computador os oferece: numa máquina virtual, por exemplo, costuma não haver brilho. A roda do mouse muda o volume e o brilho; o botão
  do meio no som deixa mudo. Bloquear, suspender, sair, reiniciar e desligar ficam no botão da bateria (ou de
  energia, em computadores sem bateria).
- **Pela linha de comando:** `perspicio-shell --toggle launcher` (ou `network`, `sound`, `brightness`,
  `notifications`, `calendar`, `power`).

## Compilar e testar sem instalar

```sh
sudo apt build-dep .
./build.sh                 # compila e roda os testes automáticos
sudo apt install libkscreen-bin python3-dbus python3-dbusmock python3-gi
./build.sh --integration   # abre a shell num KWin sem tela e confere mouse, teclado e janelas
```

## Se algo der errado

- `journalctl --user -b -u perspicio-shell` mostra o registro da shell.
- Se a shell não conseguir abrir, a sessão termina sozinha e a tela de login volta: escolha o Plasma.
- Se ela falhar durante o uso, é reiniciada sem fechar os aplicativos. Para reiniciar à mão:
  `systemctl --user restart perspicio-shell`.

## Estrutura

```text
src/apps/       aplicativos instalados (KService) e pesquisa
src/windows/    janelas do KWin, itens da dock e ocultação inteligente
src/services/   rede, som, brilho, bateria, sessão, notificações, bandeja, relógio, papel de parede
src/ui/         ícones, tecla Meta, D-Bus e tema padrão
qml/            interface: barra, dock, lançador, panels/ e controls/
session/        sessão do SDDM e unidades do systemd do usuário
tests/          testes automáticos; integration/ usa um KWin de verdade
```

Arquitetura, interfaces do KWin, medições e **limitações conhecidas**: [docs/RELATORIO.md](docs/RELATORIO.md).
O que faltou na Perspicio UI: [docs/PROPOSTAS-PERSPICIO-UI.md](docs/PROPOSTAS-PERSPICIO-UI.md).

Sem telemetria, sem publicidade e sem nenhuma conexão com a internet.
