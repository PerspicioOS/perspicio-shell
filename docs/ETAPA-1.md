# Perspicio Shell 0.2.0~teste1 — Etapa 1

Base: 0.1.2~teste2 local. C++17, Qt 6.8.2, Debian 13, Perspicio UI 0.1.5.
Não foram alterados os arquivos QML, a lógica da dock, a configuração de
atalhos, os serviços KDE ou o aspecto visual. Sem telemetria.

## Correções

- Sessão: verificação do barramento e diretório privado de execução; bloqueio
  concorrente com flock; diretório temporário exclusivo; limpeza dos arquivos
  conhecidos sem remoção recursiva. Snapshot seletivo e exato dos valores de
  ambiente do systemd via D-Bus antes de importar; rollback também em falhas
  parciais. A restauração do ambiente de ativação D-Bus é de melhor esforço,
  usando os valores anteriores do systemd (o D-Bus não permite consultar ou
  remover variáveis de ativação).
- Energia: consultas de capacidades invalidadas se o serviço mudar; respostas
  assíncronas verificadas, notificação de erro e bloqueio de pedidos concorrentes;
  nunca força reinicialização/desligamento contornando o serviço de encerramento
  cooperativo. Brilho só é confirmado depois da resposta ou evento de serviço.
- Notificações: remetente único controla substituição/fechamento; sinais de
  ação/fechamento dirigidos ao remetente. Limites de chave, texto, imagens e
  limpeza segura de temporizadores durante substituição/remoção.
- Bandeja: limita a 128 itens, oito pixmaps por mensagem e 2 MiB de dados de
  pixmaps aceitos por ícone; no máximo 2048 entradas consultadas em tema externo.
  Representações locais verificam arquivo real, tamanho de 4 MiB, dimensões até
  4096x4096 e usam raster até 256 px. Menus com orçamento de 256 nós e cinco
  níveis; descarta respostas de menu anteriores e eventos de itens não habilitados.
- Rede: compara SSID em bytes e segurança do ponto de acesso ao perfil salvo,
  valida senha e usuário, impede downgrade involuntário de perfil protegido
  para rede aberta; callbacks com geração, acompanha a conexão quando ela
  se torna visível e timeout de 45 s. Requisições antigas já enviadas ao
  NetworkManager não são desfeitas automaticamente.

## Verificação local

Compilação Release em Debian 13 amd64 com Qt 6.8.2, bibliotecas de
desenvolvimento extraídas de pacotes Debian. Perspicio UI 0.1.5 estável usada
no teste QML. Todos os programas e testes foram compilados.

CTest: 6 de 11 grupos passaram (text, dock, security, qml, static,
session-safety). Os cinco grupos apps, notifications, system, network e tray
não iniciaram porque o ambiente impossibilitou abrir um socket D-Bus
(Failed to open socket: Operation not permitted).
Executamos em separado os subconjuntos locais seguros de apps, system,
network e tray. Resultados: 85 verificações Qt Test aprovadas, incluindo
setup/cleanup, nenhuma asserção falhou; um teste QML ignorado intencionalmente
(singleton). Os dez checks estáticos e o teste com scripts simulados de
permissão, link simbólico, concorrência, falha de importação e falha de
inicialização passaram. Os testes D-Bus com dois clientes, respostas de
energia e integração da bandeja permanecem pendentes em sessão real.

O .deb foi montado com cmake install e dpkg-deb (não com dpkg-buildpackage
completo, porque a infraestrutura externa e o barramento não estão disponíveis).
As dependências ELF foram comparadas com as da versão 0.1.2~teste2: iguais.
A Perspicio UI mínima de 0.1.5 e util-linux (flock) foram declarados.
Verificação: versão do executável, sintaxe do script, metadados, arquitetura,
integridade md5 do conteúdo, ausência de RUNPATH com diretório privado de build.

## Validação pendente no Debian 13 real

- Instalar a partir do Plasma; sair e escolher Perspicio Shell no SDDM.
- Verificar retorno ao Plasma e falha/reinício do serviço sem fechar aplicativos.
- Notificações de apps distintos, atualização, ação e fechamento.
- Ícones e menus de apps usando bandeja, troca rápida de menus.
- Wi-Fi, conexão nova/protegida/salva, senha incorreta, perda e retorno da rede.
- Volume, brilho físico e externo, suspender/retomar, bloquear/desbloquear.
- Sair, desligar e reiniciar com um documento descartável não salvo.
- Conferir escala e múltiplos monitores e comportamento da dock ao maximizar.

Nenhum desligamento, bloqueio, alteração de rede ou login real foi realizado no
ambiente de compilação. Não foram feitas medições de PSS ou CPU nesta etapa.
Os erros novos usam tr() em português (a infraestrutura de tradução permanece
como na base). A internacionalização completa continua planejada para refinamento.

Com os fontes, executar ./build.sh e, com os pré-requisitos indicados no README,
./build.sh --integration. Manter a sessão Plasma instalada para recuperação.
Não publicar antes de aprovar a candidata em máquina real.
