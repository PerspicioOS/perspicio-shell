# Perspicio Shell

Shell gráfica própria do **Perspicio OS** (versão 0.2.0~teste5+ui3 (Etapa 5 de desenvolvimento)): barra superior, dock, lançador de aplicativos e
uma sessão separada na tela de login. C++17, Qt 6, QML e Perspicio UI, com o KWin em Wayland como
gerenciador de janelas. Licença MIT.

![Área de trabalho](docs/imagens/area-de-trabalho.png)

## Instalar no Perspicio OS (Debian 13)

Precisa da Perspicio UI 0.1.5 estável (`qml6-module-perspicio-ui`), que vem do repositório APT oficial.

```sh
./build-deb.sh                                    # instala o necessário para compilar e gera o .deb
sudo apt install ../perspicio-shell_0.2.0~teste5+ui3_amd64.deb
```

Saia da sessão e, na tela de login, escolha **Perspicio Shell** na lista de sessões. O **Plasma continua
instalado, igual e como padrão**: para voltar a ele, saia e escolha Plasma.

Remover: `sudo apt remove perspicio-shell`. Faça isso a partir do Plasma. Sobra só
`~/.config/Perspicio/Shell.conf`, com os aplicativos fixados.

## Usar

- **Lançador:** botão no canto superior esquerdo ou tecla **Meta**. Digite para pesquisar (com ou sem
  acento), setas para escolher, Enter para abrir. Botão direito fixa na dock. A grade em tela cheia
  se adapta ao monitor; role para ver todos os aplicativos. Esc limpa a pesquisa e, quando vazia,
  fecha o lançador; também pode fechá-lo pelo botão no canto superior ou pela tecla Meta.
- **Dock:** só ícones; o nome aparece na dica, com o mouse parado. A bolinha branca marca os aplicativos abertos,
  inclusive minimizados, e fica vermelha quando um deles pede atenção. Clique abre, alterna entre as janelas do aplicativo e minimiza. Arraste para reordenar; botão
  direito para fixar, abrir outra janela ou fechar; botão do meio abre outra janela. Ela se esconde quando
  uma janela a cobre e volta quando o mouse encosta na borda de baixo.
- **Área de trabalho:** botão direito abre a pasta da área de trabalho, as configurações de aparência, tela e sistema. O PConfig 0.1.4 (prévia) aplica o papel de parede diretamente à shell; o Plasma permanece independente.
- **Indicadores:** mudanças de volume e brilho exibem um indicador temporário, sem tomar foco. Teclas físicas de brilho dependem dos eventos do serviço de energia do KDE.
- **Barra:** clique em cada botão para abrir o painel e de novo para fechar. Rede, som e brilho só aparecem
  quando o computador os oferece: numa máquina virtual, por exemplo, costuma não haver brilho. A roda do mouse muda o volume e o brilho; o botão
  do meio no som deixa mudo. Bloquear, suspender, sair, reiniciar e desligar ficam no botão de energia permanente,
  em um painel centralizado de ações diretas (sem confirmação adicional da shell). Esc ou clique fora fecha sem executar.
  A bateria aparece separadamente com carga de até 20% ou em estado de carga/cheia/espera na tomada;
  passe o mouse sobre o botão de energia para consultar o nível mesmo quando o indicador estiver oculto.
- **Bloqueio:** o botão Bloquear e o atalho do KDE usam o KScreenLocker real. A sessão Perspicio
  seleciona um tema de bloqueio próprio, com cartão central e controles de autenticação do sistema.
  A sessão Plasma e as políticas de bloqueio do KDE não são alteradas. Veja a [Etapa 5](docs/ETAPA-5.md)
  para conhecer a seleção de tema, os testes e a recuperação.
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
lockscreen/     tema QML do KScreenLocker (carregado somente ao bloquear)
session/        sessão do SDDM e unidades do systemd do usuário
tests/          testes automáticos; integration/ usa um KWin de verdade
```

Arquitetura, interfaces do KWin, medições e **limitações conhecidas**: [docs/RELATORIO.md](docs/RELATORIO.md).
Etapa 5, resultados de testes e limitações: [docs/ETAPA-5.md](docs/ETAPA-5.md).
Etapa 4, resultados de testes e limitações: [docs/ETAPA-4.md](docs/ETAPA-4.md).
Etapa 3, resultados de testes e limitações: [docs/ETAPA-3.md](docs/ETAPA-3.md).
O que faltou na Perspicio UI: [docs/PROPOSTAS-PERSPICIO-UI.md](docs/PROPOSTAS-PERSPICIO-UI.md).

Sem telemetria, sem publicidade e sem nenhuma conexão com a internet.
