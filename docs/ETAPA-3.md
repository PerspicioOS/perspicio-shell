# Perspicio Shell 0.2.0~teste3 — Etapa 3: lançador em tela cheia

Base: teste2 aprovada pelo usuário, que permanece preservada separadamente.
C++17, Qt 6.8, QML, Perspicio UI 0.1.5, Debian 13 amd64, MIT.

## Escopo

- Uma superfície layer-shell Overlay com os quatro lados ancorados ao monitor
  selecionado por Panels. exclusionZone -1: cobre a tela inclusive a barra, sem
  reservar ou alterar área útil. Mantém o modo de foco sob demanda dos painéis.
- Composição própria da Perspicio UI: SearchField centralizado, título discreto
  em telas largas, botão de fechar, grade em linhas completas com ícones
  temáticos de 60 px (48 px no modo compacto), espaçamento responsivo, barra
  de rolagem somente quando necessária. O tamanho físico dos ícones continua
  proporcional ao DPR pela AppIcon existente.
- Mostra os aplicativos elegíveis do catálogo atual, em ordem alfabética sem
  busca, com o mesmo ranking da teste2 quando pesquisados. Não mostra entradas
  ocultas; nenhum limite artificial ao catálogo. Só os delegados da área
  visível, mais o item atual, precisam existir. Não há grupos ou categorias
  novos nesta etapa.
- Abre no botão superior esquerdo, Meta, Alt+F1 ou interface já existente.
  Área livre fora da grade (inclusive a posição antiga do botão), X, Meta e
  Esc com pesquisa vazia fecham. Esc com texto limpa primeiro. Mantém Enter,
  setas, Tab/Shift+Tab, Page Up/Down, digitação/edição de pesquisa, clique,
  rolagem por arraste e menu de contexto para abrir/fixar/desafixar.
  O menu é Popup.Item e retém o ID do aplicativo, mesmo após mudança de índice.
- Fundo da própria Perspicio UI: desfoque do compositor, quando disponível,
  sobre o conteúdo atrás da janela (não necessariamente o papel de parede);
  fallback opaco com as cores claro/escuro ou quando a transparência foi
  reduzida. Nenhuma captura, segunda decodificação de papel de parede ou
  shader. Um único timer de atualização de desfoque, não periódico.
- PanelLoader continua criando sob demanda e destruindo a janela ao fechar;
  mantém os caches limitados e o modelo incremental da teste2. Nenhuma
  dependência nova, serviço, polling ou telemetria.
- Todo src/, session/ e os demais arquivos QML são iguais à teste2. Nenhuma
  alteração na dock, barra, painel de energia, tela de bloqueio ou serviços.

## Testes reais disponíveis

- Qt Test: 13 resultados aprovados no novo grupo launcher (11 casos + init/
  cleanup). 1.000 arquivos .desktop descartáveis, mais uma entrada NoDisplay.
  Verificação visual e de geometria em 640x480, 1366x768, 1920x1080 e
  2560x1440 (temas claro e escuro, QPA offscreen); virtualização e acesso ao
  último item; teclado, busca com/sem acento, estado vazio, arraste; menu
  contextual com mudança de filtro, fixação do ID correto; lançamento por
  Enter, clique e menu confirmado por marcador criado pelo Exec descartável;
  30 ciclos com destruição efetiva da janela.
- CTest: 9/14 grupos aprovados; apps, notifications, system, network e tray
  não iniciaram devido a bloqueio de sockets Unix do D-Bus. Subconjuntos
  locais de apps, system, network, tray aprovados (24 resultados, incluindo
  setup/cleanup). Total de Qt Test: 113 resultados aprovados nos grupos
  executados e subconjuntos, 0 falhas de asserção e 1 singleton QML
  intencionalmente ignorado. Testes anteriores de segurança e sessão mantidos.
- Regressão de desempenho: catálogos de 1.000 e 10.000 continuam passando,
  com 10 e 19 resets nas respectivas sequências; 7.000 eventos de geometria
  da dock não geraram nenhuma resolução de aplicativos nem buscas de
  metadados. O modelo não cresceu no teste sintético de 50 ciclos anterior.
- O roteiro de integração KWin foi adaptado para a nova geometria e testa
  maximização/área útil, Meta e segundo monitor, escala 150%. Não executado
  aqui: compositor e barramento de sessão indisponíveis. Não foi possível
  medir a sessão gráfica real ou verificar o efeito visual do desfoque.

## Medições do ciclo de vida da interface

Três execuções separadas, Release, QPA offscreen/software, com limites de
alocador e cache de pixmaps da shell; catálogo de 1.000 entradas de teste
(com o mesmo ícone de tema). 30 ciclos por execução: criar, expor janela,
pesquisar, fechar (fundo/Meta simulada/Esc), verificar destruição.
A mediana dos tempos por ciclo foi 13.57 ms
(no ambiente de teste; não é latência medida na sessão Wayland real).

| Momento (PSS do processo de teste) | KiB | MiB |
|---|---:|---:|
| Antes de abrir pela primeira vez | 53051 | 51.81 |
| Após o 1º ciclo | 63967 | 62.47 |
| Após o 10º ciclo | 65707 | 64.17 |
| Após o 30º ciclo | 65935 | 64.39 |

Houve aquecimento inicial de Qt/QML/recursos de ícones; entre o 10º e 30º
ciclo, a mediana aumentou 228 KiB.
Não significa ausência comprovada de vazamentos. Esses PSS incluem o
executável de teste, Qt Test, o catálogo artificial e a engine QML, não
são comparáveis diretamente aos 45,9 MiB do Pulse na sessão real da teste1.
A nova janela de tela cheia tem mais pixels que o painel anterior e pode
consumir temporariamente mais memória aberta. Medir novamente no Pulse
na máquina física, antes e após abrir/fechar (enquanto o lançador estiver
aberto o Pulse ficará atrás; a medição pode ser feita em outro monitor).
As medições brutas estão em docs/benchmarks/etapa-3.

## Empacotamento

Pacote montado com cmake install + dpkg-deb sob a SDK Debian 13, preservando
as dependências e unidades de sessão da teste2; NEEDED, ausência de RUNPATH
privado, versão, arquitetura e integridade verificadas. Não foi executado
dpkg-buildpackage completo por limitação do ambiente isolado. O código-fonte,
scripts de compilação, documentação e testes ficam no ZIP. Nada publicado.

## Validação manual

Abra a sessão Perspicio Shell no monitor físico. Clique no lançador e
verifique tela cheia, desfoque, ícones, barra de rolagem (se muitos apps),
pesquisa, teclado e menu contextual; feche por X, Meta, Esc e canto superior
esquerdo. Teste fixação na dock, janela maximizada, tela cheia, temas
claro/escuro, monitor adicional se disponível e o Pulse após vários ciclos.
Os painéis de energia e bloqueio só serão modificados nas próximas etapas.
