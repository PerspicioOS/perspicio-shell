# Perspicio Shell 0.2.0~teste2 — Etapa 2: desempenho

Base: 0.2.0~teste1 aprovada no Debian 13 do usuário.
Medição real fornecida pelo usuário na teste1: 45,6 MiB PSS no processo
principal, 292 KiB no outro processo (aprox. 45,9 MiB juntos) e 0,0% de CPU
na captura do Pulse. Não representa o desktop completo.

## Implementação

- Catálogo de aplicativos: snapshot sob demanda limitado a aproximadamente
  1 MiB de custo de metadados; catálogos maiores continuam completos, mas não
  ficam retidos neste cache. KService continua a fonte das entradas e a
  abertura dos aplicativos resolve novamente a entrada, sem executar dados
  armazenados no cache.
- Metadados e resolução de janelas: QCache LRU de 256 KiB e 128 KiB de
  custo estimado, incluindo chaves. Invalidação em KSycoca::databaseChanged;
  nenhum timer de varredura. StartupWMClass e nome do executável continuam
  com as mesmas prioridades, em uma consulta de fallback ao catálogo.
- Lançador: normalização Unicode equivalente à anterior, com caminho rápido
  para ASCII; pesquisas progressivas reutilizam candidatos quando a extensão
  de palavras só pode restringir o resultado. A pesquisa ainda aceita apagar
  texto, trocar termos e acentos. Empates por índice original. Quando possível,
  atualiza linhas por blocos, sem reset; alterações da relevância ou mudanças
  muito fragmentadas ainda usam reset para evitar custo quadrático.
- A pesquisa continua selecionando o primeiro item, como na interface aprovada.
  O menu de contexto usa o ID capturado ao abrir, evitando lançar outro app
  se o catálogo mudar enquanto o menu estiver aberto.
- Dock: eventos que mudam somente geometria ou área de trabalho não reagrupam
  itens. A lógica de Overlap, barra de borda, abertura/ocultação e tempos das
  animações permaneceram intactos. Atualizações reais e mudanças do catálogo
  continuam reconstruindo os dados necessários.
- Ícones: cache de pixmaps temáticos de até 2 MiB de custo, incluindo overhead
  estimado; limite de 2 MiB também no QPixmapCache do Qt. Cache temático é
  invalidado por alterações do catálogo, paleta e assinatura do tema do Qt.
  Arquivos absolutos passam novamente pela validação SafeIcon e não permanecem
  no cache próprio; os ícones dinâmicos da bandeja, janela e avisos conservam
  seus IDs. QML pede nova imagem após evento de invalidação conhecido e não
  mantém cache de imagens de painéis fechados. Texturas em uso não fazem parte
  desses limites; não é um limite de todo o consumo da shell.
- Os painéis já eram criados sob demanda e destruídos ao fechar; isso foi
  preservado. Nenhum serviço, biblioteca extra, polling ou telemetria.

## Comparação reproduzível

Debian 13 amd64, Qt 6.8.2 Release, mesma SDK e configurações offscreen, pastas
temporárias isoladas. Executável de teste compilado a partir do mesmo
tests/tst_performance.cpp nas duas versões. Três execuções alternadas por
versão, medianas dos resultados, sem compilação concorrente. O teste gera
1.000 e 10.000 registros simulados, 1.000 entradas .desktop reais no teste de
KService, 15 consultas por sequência (9 repetições), 50 ciclos de criação/
destruição de modelo e 7 x 1.000 eventos de geometria com 50 janelas/20 fixados.
Resultado bruto e mediana em docs/benchmarks, não usa aplicativos pessoais.

| Métrica (ms) | teste1 | teste2 |
| --- | ---: | ---: |
| Construção do modelo de 1.000 | 1,508 | 1,064 |
| Construção do modelo de 10.000 | 15,029 | 9,747 |
| Sequência de 15 pesquisas de 1.000 | 1,540 | 1,132 |
| Sequência de 15 pesquisas de 10.000 | 14,780 | 10,633 |
| Reabrir/pesquisar/fechar modelo de 1.000 | 1,471 | 0,821 |
| 1.000 eventos de geometria da dock | 35,012 | 0,512 |
| 1.000 pares find/resolve KService | 5,034 | 2,825 |
| Catálogo real de 1.000, primeira leitura | 3,489 | 3,311 |
| Catálogo real de 1.000, cache quente | 3,619 | inferior a 0,001 |

Resets de modelo nas sequências: 138 para 10 (1.000) e 138 para 19
(10.000). Resoluções da dock nos 7.000 eventos: 350.000 para zero; buscas de
metadados: 140.000 para zero. Nenhum item precisava ser redesenhado.

PSS de /proc/self/smaps_rollup, KiB, medianas:

| Cenário | teste1 | teste2 |
| --- | ---: | ---: |
| Modelo 1.000 após pesquisa | 35.263 | 35.237 |
| Modelo 10.000 após pesquisa | 43.507 | 42.665 |
| Depois do 1º ciclo de reabertura | 41.067 | 40.317 |
| Depois do 10º ciclo | 41.067 | 40.317 |
| Depois do 50º ciclo | 41.067 | 40.317 |

Sem crescimento de PSS observado no ciclo sintético. Não constitui garantia
de ausência de vazamentos nem mede a sessão Wayland real, GPU, papel de
parede, KWin ou serviços da sessão. A medição no Pulse do usuário será
necessária para comparar com 45,9 MiB e 0% em repouso. Tempos inferiores a
1 microssegundo no cache quente são sujeitos a ruído de temporização.

## Testes e pacote

Qt Test: 100 verificações aprovadas no total, incluindo setup/cleanup;
um singleton QML ignorado intencionalmente. CTest: 8/13 grupos aprovados
(text, dock, security, qml, performance, optimization, static, session-safety).
Os grupos apps, notifications, system, network, tray não iniciaram pelo
bloqueio de sockets Unix; subconjuntos locais seguros de apps, system, network
e tray foram executados separadamente e passaram. Os testes de segurança da
Etapa 1 foram mantidos. Nenhuma integração Wayland real foi executada.
O sinal de mudança de paleta Qt é depreciado em Qt 6.8 mas ainda funcional;
não substituímos por novos serviços ou polling.

O pacote foi montado com cmake install e dpkg-deb, com metadados de
dependência da teste1 (NEEDED idêntico), integridade md5, versão, arquitetura,
ausência de RUNPATH privado e script de sessão idêntico verificados.
Não executamos dpkg-buildpackage completo nesta infraestrutura isolada.
Nenhuma modificação no GitHub.

## Reproduzir

Em Debian 13 com as dependências do README, rodar ./build.sh. Para comparar
com a teste1, copiar tests/tst_performance.cpp para os fontes da teste1,
adicionar shell_test(performance) em tests/CMakeLists.txt e incluir
performance no grupo de execução local. Compilar Release e executar pelo
isolated.sh local em ambos. Não executar benchmarks em paralelo.

Validação no computador: abrir/fechar o lançador várias vezes, pesquisar
com acentos, pressionar Enter/Esc, instalar/remover um aplicativo de teste,
usar os menus da dock, mover/maximizar/minimizar janelas, conferir temas e
ícones, painel de energia e brilho. Medir PSS/CPU em repouso e após os
ciclos com Pulse; manter a sessão Plasma disponível.
