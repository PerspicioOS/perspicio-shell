# Relatório técnico: Perspicio Shell 0.1.1

## 0. O que mudou na 0.1.1

| Problema | Causa | Correção |
|---|---|---|
| Botões da barra reagiam ao mouse, mas não ao clique | O `TapHandler` do Qt, na política padrão, não toma o clique para si. O fundo da barra, que fecha os painéis, recebia o mesmo clique: o painel era criado e destruído em cerca de 0,5 ms, sem erro no registro. A tecla Meta e o D-Bus não passam por ali | Cada botão toma o próprio clique (`ReleaseWithinBounds`) |
| O segundo clique não fechava o painel (oculto pelo anterior) | O painel comparava objetos de monitor, e o Qt cria um novo a cada consulta | Comparação pelo nome do monitor |
| Cliques de mais de 0,8 s ignorados | O Qt os trata como toque longo | Limite desligado nos botões da barra e na dock |
| Primeira dica de cada ícone da dock no topo da tela | A janela arredondava a largura depois de aberta, e o Qt reenviava a posição sem a altura | A dica já abre com tamanho inteiro |

Os testes da 0.1.0 abriam os painéis só pelo D-Bus e, por isso, não viam a primeira falha. Os novos clicam na barra com o mouse.

A falha de suspensão e retomada em máquinas virtuais (VirtIO/QXL) também acontece no Plasma. Nada foi mudado por causa dela.

## 1. Como funciona

```text
SDDM ─ sessão "Perspicio Shell"
  └─ perspicio-shell-session        prepara o ambiente, como o startplasma-wayland
       └─ perspicio-shell-session.target   (systemd do usuário)
            ├─ plasma-kwin_wayland   KWin e Xwayland          ┐
            ├─ plasma-kded6          bandeja, senhas de rede,  │ unidades do KDE,
            │                        teclas de volume          │ já instaladas,
            ├─ plasma-powerdevil     brilho, suspensão, teclas │ sem alteração
            ├─ plasma-polkit-agent   pedidos de senha          ┘
            ├─ perspicio-shell       barra, dock, lançador, painéis, avisos, papel de parede
            └─ início automático     aplicativos do ~/.config/autostart
```

Não são iniciados: `plasmashell`, `ksmserver`, `krunner` e o restante do Plasma.

A shell é um único processo. A lógica está em C++ (`src/`) e a interface em QML (`qml/`), sobre a Perspicio UI 0.1.4 do
pacote oficial, sem cópias do código dela.

## 2. Interfaces do KWin usadas

Conferidas no código-fonte e em execução no KWin 6.3.4. O Debian 13 traz o 6.3.6, da mesma série.

| Interface | Uso | Observação |
|---|---|---|
| `zwlr_layer_shell_v1` | Barra, dock, painéis, avisos, papel de parede | Módulo QML oficial `org.kde.layershell` |
| `org_kde_plasma_window_management` | Janelas da dock, posição, ativar, minimizar, fechar | **Restrita.** Liberada por `X-KDE-Wayland-Interfaces` em `org.perspicioos.shell.desktop`, cujo `Exec=` precisa apontar para o executável |
| `org_kde_plasma_virtual_desktop_management` | Saber qual área de trabalho está ativa | |
| `org_kde_kwin_blur_manager`, `org_kde_kwin_slide_manager` | Desfoque e animação de entrada | Pelo KF6WindowSystem |
| `org.kde.kglobalaccel` (D-Bus) | Tecla Meta | Mesmo nome de ação do Plasma: a tecla configurada vale nas duas sessões |
| `org.kde.Shutdown` (D-Bus) | Sair, reiniciar, desligar | Fecha os aplicativos com calma e respeita quem tem algo por salvar |

Nenhuma interface privada do Qt é usada; o pacote não fica preso a uma versão exata dele.

**Avaliado e descartado:** `kde_screen_edge_v1`, a ocultação de painéis do próprio KWin. Ela não avisa o programa quando a
dock reaparece, e a dock flutua a 10 px da borda, fora do alcance do mouse encostado nela. No lugar, há uma faixa
invisível de 1 px, da largura da dock, que só existe enquanto uma janela a cobre.

## 3. Serviços do sistema

| Função | Quem responde |
|---|---|
| Rede | NetworkManager (NetworkManagerQt). Senhas vão direto para ele |
| Som | PipeWire, pela interface `pipewire-pulse` (PulseAudioQt) |
| Bateria | UPower |
| Brilho | Serviço de energia do KDE; sem ele, systemd-logind |
| Bloquear, suspender | systemd-logind |
| Aplicativos | KService (entradas `.desktop` de DEB, Flatpak e AppImage) e KIO para abrir |
| Bandeja | StatusNotifierItem e menus por D-Bus |
| Notificações | A própria shell (`org.freedesktop.Notifications` 1.2) |

Tudo chega por avisos. O único cronômetro constante é o do relógio, que acorda uma vez por minuto, na virada.

## 4. Segurança e privacidade

- Roda como usuário comum e recusa o administrador. Não instala serviços do sistema, regras do polkit ou programas setuid.
- Nenhum código de rede; `tests/static.sh` confere isso a cada compilação.
- Texto de outros programas (avisos, bandeja, nomes de redes) é mostrado como texto puro. Imagens recebidas têm tamanho e
  formato conferidos antes da leitura. Imagens externas citadas em avisos nunca são carregadas.
- Notificações ficam só na memória, no máximo 50, até o fim da sessão.

## 5. O que não muda no Plasma

- O pacote não tem scripts de instalação e não altera arquivos de outros pacotes, o SDDM ou a sessão padrão.
- **Sessão padrão:** sem uma escolha anterior, o SDDM usa a primeira sessão em ordem alfabética. Com o nome natural,
  `perspicio-shell.desktop`, a shell passaria à frente de `plasma.desktop` e viraria o padrão em instalações novas. Por isso o
  arquivo se chama `session-perspicio-shell.desktop`.
- A configuração do Plasma é só lida (papel de parede, tema, idioma). O que os dois compartilham são as configurações do
  KWin e dos aplicativos, como em qualquer login do mesmo usuário. No arquivo de atalhos, a ação do lançador já existente
  é reaproveitada, com a mesma tecla.
- Ao sair, as variáveis de ambiente do usuário voltam a ser as de antes.

## 6. Testes feitos

**Ambiente.** O repositório do Debian não era acessível onde a shell foi construída. Foi usado um sistema completo (systemd,
logind, NetworkManager, PipeWire) com Ubuntu 25.04, que tem a mesma geração de pacotes: KWin 6.3.4 (Debian 13: 6.3.6), Qt
6.8.3 (6.8.2), GCC 14.2 e glibc 2.41. A Perspicio UI, o Branding, o Defaults e os aplicativos eram os pacotes oficiais do repositório APT.

- **Automáticos (`ctest`), 9 conjuntos:** pesquisa, aplicativos DEB/Flatpak/AppImage, dock, ocultação, notificações, bateria, brilho,
  sessão, papel de parede, tema, rede, bandeja, QML e regras do projeto.
- **Integração (`tests/integration/run.py`):** a shell num KWin de verdade, sem tela, com mouse e teclado simulados: abrir, minimizar,
  reordenar, ocultar, maximizar, tela cheia, tecla Meta, pesquisa, cliques em cada botão da barra (abrir, manter, fechar e trocar), dicas da dock, avisos,
  dois monitores e escala de 150%. São 65 verificações. Rede, som e brilho são simulados.
- **À mão, em 1366 × 768, com captura de tela:** temas claro e escuro, desfoque, menus, bandeja, Wi-Fi e bateria simulados,
  bloqueio, saída, reinício após falha, falha na abertura, uso do Plasma logo depois, instalação e remoção.

**Medições**, em 1366 × 768 com um monitor, sem placa de vídeo:

| | |
|---|---|
| Processador, parada por 60 s | abaixo de 0,02% |
| Memória (PSS) ao abrir | 40 a 50 MB |
| Memória depois de usar todos os painéis | 50 a 75 MB |
| A mesma shell desenhando por OpenGL (llvmpipe) | cerca de 280 MB |

Por isso o desenho é feito pelo processador, como no Pulse. O desfoque e as animações de entrada são do KWin, na placa de vídeo.

**O que ainda precisa ser conferido no seu computador:** login pelo SDDM, brilho e bateria reais, conexão com uma rede Wi-Fi real,
suspensão, encaixe de um segundo monitor e compilação no Debian 13 (o workflow também a faz).

## 7. Limitações conhecidas

- **Área de trabalho sem ícones** e sem menu de contexto. A pasta continua acessível pelo Fine.
- **Trocar o papel de parede** nas Configurações do KDE não funciona nesta sessão, porque quem atende é o plasmashell. A shell
  mostra o último escolhido no Plasma ou, sem escolha, o do tema do Perspicio OS.
- **Volume e brilho pelo teclado** funcionam (serviços do KDE), mas sem o aviso grande no meio da tela; os indicadores da barra mudam.
- **Rede:** VPN, redes corporativas (802.1X), WEP e redes ocultas são configuradas no módulo do KDE, aberto pelo painel.
- **Som:** só a saída. Microfone e volume por aplicativo ficam nas Configurações.
- **Bandeja:** ícones antigos do X11 (XEmbed) não aparecem; os atuais, sim.
- **Menus da dock e da barra** fecham com um clique fora, mas não com Esc, porque essas superfícies não recebem o teclado.
- **Dock em todos os monitores**, mostrando as janelas de todos eles.
- **Ocultação inteligente:** a dock se esconde quando há uma janela sobre ela na área de trabalho atual, mesmo que outra esteja à frente.
- Interface só em português nesta versão.
