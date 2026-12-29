# Perspicio Shell 0.2.0~teste4 — Etapa 4: energia e sessão

Base: teste3 aprovada pelo usuário. C++17, Qt 6.8, QML, Perspicio UI 0.1.5,
Debian 13 amd64, MIT. Somente TopBar.qml e panels/PowerPanel.qml mudaram
na interface; src/, session/, lançador, dock e demais painéis são idênticos.

## Implementação

- Botão de energia permanente, independente da existência/nível da bateria.
  O indicador passivo, à sua esquerda, aparece se Battery.present e
  (Battery.percentage <= 20 ou Battery.charging). O segundo termo usa a
  semântica existente do UPower: Charging, FullyCharged ou PendingCharge.
  Assim, inclui carregamento, carga completa e espera de carga na tomada.
  Ao desconectar acima de 20%, volta a ficar oculto; desktops sem bateria
  não exibem o indicador. A descrição de bateria/tempo permanece consultável
  na dica do botão de energia mesmo quando o indicador está escondido.
  A posição do botão de energia não muda quando o indicador aparece.
- Painel centralizado sobre superfície temporária layer-shell Overlay, com
  quatro lados ancorados, exclusionZone -1, foco sob demanda. Não reserva área
  útil, não altera janelas, não copia/decode wallpaper, não usa shaders.
  Usa desfoque nativo do KWin quando disponível, scrim da biblioteca e
  GlassPanel com bordas/cores Perspicio UI; respeita o tema e transparência
  reduzida. Sem efeito de desfoque, card opaco e fundo escurecido.
- Exibe somente cinco ações: Desligar, Reiniciar, Suspender, Sair, Bloquear.
  Sem pergunta, etapa de confirmação, título adicional, contagem regressiva
  ou botão de ação padrão. Não introduz hibernação ou tela de bloqueio nova.
  Suspender/reiniciar/desligar continuam condicionados às capacidades do
  serviço. Tab/setas selecionam, Enter/Espaço executam apenas o botão focado,
  Esc/clique fora fecham sem executar. Ao abrir, foco neutro: Enter/Espaço
  isolados não executam nada. Mudança de capacidades retorna ao foco neutro,
  arraste entre botões não aciona operações. O despacho ocorre uma única vez
  e continua pelo Session existente, com validação e proteção de duplicidade.
- Apenas a confirmação adicional da Shell foi retirada: logind/polkit,
  encerramento cooperativo pelo org.kde.Shutdown, notificações de falhas e
  pedidos de salvar dados dos aplicativos continuam inalterados. Nenhuma
  operação forçada foi adicionada. PanelLoader continua criando sob demanda
  e destruindo a superfície ao fechar. Um timer de desfoque de disparo único
  somente enquanto aberto, sem polling, serviços novos ou telemetria.

## Testes

- Novo grupo power: 18 resultados Qt Test aprovados, incluindo init/cleanup.
  Cinco ações diretas verificadas por FakeSession, sem desligar/reiniciar/
  suspender/bloquear/sair de nenhuma sessão real; teste adicional com
  PanelLoader real e mock injetado antes de clicar confirma chamada única e
  destruição. Foco neutro, teclado, Esc, clique fora, espaço entre botões,
  arraste e capacidades indisponíveis/mudando. Geometrias 320x480, 640x480,
  1366x768, 1920x1080, 2560x1440, claro e escuro, em QPA offscreen.
  Bateria: ausência, descarga a 60/21/20/0%, 63% carregando, 100% cheia,
  espera de carga a 80%, desconexão e remoção; ícone de energia permanente,
  informação disponível na dica e posição preservada, sem polling.
- CTest: 10/15 grupos aprovados. Os cinco grupos apps, notifications,
  system, network e tray não iniciaram devido à restrição de sockets Unix
  do D-Bus. Subconjuntos locais seguros de apps, network, system, tray
  passaram separadamente (24 resultados). Total 131 resultados Qt Test
  aprovados (inclui setup/cleanup), nenhuma falha de asserção entre os
  executados; um singleton QML intencionalmente ignorado. Todos os testes
  anteriores de segurança e desempenho executáveis passaram; modelo de
  lançador com 1.000 e 10.000 entradas, teste de dock sem resoluções
  desnecessárias, e validação do lançador em tela cheia.
- Roteiro de integração KWin atualizado para distinguir janelas normais
  de sobreposições de tela cheia, energia em janela maximizada e segundo
  monitor, abertura/fechamento sem executar ações. Não executado neste
  ambiente por falta de compositor e D-Bus utilizável. O desfoque real,
  a capacidade/autorizações de energia, a sessão física e as notificações
  de falhas continuam pendentes de validação no Debian 13 do usuário.

## Ciclo de vida e memória (medição sintética)

Três processos de teste separados, Qt 6.8.2 Release, QPA offscreen/software,
limites de alocador e QPixmapCache iguais à shell. 30 ciclos de abertura/
fechamento do PanelLoader real em cada processo, alternando clique no
fundo, Esc e toggle; cada janela é destruída. Sem logind no ambiente,
apenas Sair/Bloquear estão disponíveis nesse benchmark; os cinco botões
foram testados separadamente com backend simulado. Não é medida de
latência nem PSS da sessão Wayland real.

| Métrica | Mediana |
|---|---:|
| Tempo do ciclo abrir/fechar | 2.77 ms |
| PSS antes da primeira abertura | 49.58 MiB |
| PSS após 1º ciclo | 58.98 MiB |
| PSS após 10º ciclo | 59.23 MiB |
| PSS após 30º ciclo | 59.22 MiB |

O aumento inicial corresponde ao carregamento de recursos Qt/QML no
processo de teste. Entre o décimo e trigésimo ciclos o PSS variou
-12 KiB na mediana (tendência de
estabilização; não prova ausência de vazamentos). O processo de teste
inclui Qt Test, QQmlEngine e bibliotecas de simulação. Verificar PSS e
CPU no Pulse na sessão física, antes e depois dos ciclos.
Dados brutos em docs/benchmarks/etapa-4.

## Empacotamento e validação física

Pacote montado com cmake install e dpkg-deb, na SDK Debian 13 do ambiente
isolado, mesmas dependências da teste3, NEEDED, RUNPATH relativo e scripts
de sessão idênticos, versão, arquitetura e integridade verificados.
Não foi executado dpkg-buildpackage completo por restrição D-Bus.
Não foi publicado nem alterado o GitHub.

No computador: verifique o ícone permanente em tomada/bateria, a dica com
percentual, o painel sem textos extras, clique fora/Esc sem ação, teste
bloquear e suspender, e salve todo trabalho antes de testar sair,
reiniciar ou desligar (não têm mais confirmação da Shell). Verifique a
dock, lançador, temas, caso tenha segundo monitor e PSS/CPU pelo Pulse.
