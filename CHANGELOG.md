# Mudanças

## Tema SDDM 0.1.0 (versão oficial)

- Primeira versão oficial do tema de login opcional (`perspicio-sddm-theme`), igual à 0.1.0~teste2.

## 0.2.0 (versão oficial)

- Consolida as melhorias e correções das etapas de desenvolvimento da 0.2.0.
- Preserva o comportamento validado na revisão teste5+ui3, com correção dos cliques do lançador e do layout do menu contextual.
- Versão do pacote e do executável sem sufixos de teste.

## 0.2.0~teste5+ui2 (revisão visual da Etapa 5)

- Ações da tela bloqueada com ícone e legenda, estilo painel de energia.
- Inclui a fonte de um tema SDDM Qt6 opcional, empacotado separadamente.
- Preserva a validação PAM, KScreenLocker, o executável e os serviços.

## 0.2.0~teste5+ui1 (revisão visual da Etapa 5)

- Removido o botão de teclado virtual da tela de bloqueio.
- Ícones de olho e olho riscado para mostrar/ocultar senha.
- Sem alterações no backend, no executável ou nas regras de autenticação. A revisão do pacote mantém a versão interna da Shell teste5.

## 0.2.0~teste5 (desenvolvimento — Etapa 5)

- Tela de bloqueio centralizada em Perspicio UI, selecionada somente na sessão Perspicio.
- Mantém KWin, KScreenLocker, PAM, política de bloqueio e fallback nativo.
- Senha limpa ao enviar, falhar ou suspender; sem captura de tela, serviços novos ou dados coletados.

## 0.2.0~teste4 (desenvolvimento — Etapa 4)

- Painel de energia e sessão centralizado, apenas com botões de ação direta.
- Ícone de energia permanente; indicador de bateria separado, visível em carga baixa ou na tomada (estado de carga do UPower).
- Mantém as proteções de autorização e encerramento cooperativo e as demais superfícies.

## 0.2.0~teste3 (desenvolvimento — Etapa 3)

- Lançador em tela cheia no monitor escolhido, com grade responsiva, pesquisa e ícones maiores.
- Vidro Perspicio UI, desfoque nativo quando disponível e fundo opaco de reserva.
- Mesma busca, atalhos, menu contextual, catálogo e caches limitados; janela descartada ao fechar.
- Demais superfícies e serviços inalterados.

## 0.2.0~teste2 (desenvolvimento — Etapa 2)

- Pesquisa de aplicativos reutiliza candidatos de prefixos e atualiza o modelo somente quando necessário.
- Catálogo, metadados, resolução de janelas e ícones têm caches com orçamento de memória e invalidação.
- Dock ignora mudanças que não afetam seus itens; a ocultação e as animações permanecem intactas.
- Testes de desempenho comparáveis à teste1, sem serviços adicionais.

## 0.2.0~teste1 (desenvolvimento — Etapa 1)

- Sessão: ambiente privado e restauração seletiva; tratamento de falhas de energia e bloqueio.
- Notificações isoladas por remetente D-Bus, mensagens e imagens limitadas.
- Bandeja: limites de entradas, ícones e menus, proteção contra respostas antigas.
- Rede: validação do perfil e do SSID original, descarte de respostas obsoletas e espera limitada.
- Nenhuma alteração visual ou substituição de serviços do Plasma.

## 0.1.2~teste2 (prévia local)

- Volta à lógica original de visibilidade da dock para diagnosticar a maximização; demais mudanças preservadas.

## 0.1.2~teste1 (prévia local)

- Indicadores de volume e brilho por eventos, menu contextual da área de trabalho e papel de parede próprio via PConfig.
- Dock responde à janela ativa do monitor, respeita tela cheia e espera 120 ms antes de mudar de visibilidade.
- Painéis guardam o nome do monitor, e respostas antigas do serviço de brilho são descartadas.

## 0.1.1 (2026-12-25)

Correções na barra superior:

- Os botões respondem ao clique. O painel abria e era fechado no mesmo instante, porque o fundo da barra recebia o mesmo clique.
- Clicar de novo no mesmo botão fecha o painel, e o botão fica destacado enquanto ele está aberto.
- Cliques demorados (mais de 0,8 s) também valem.
- Os painéis de som e de brilho avisam se a saída de som ou a tela some enquanto estão abertos.

Dock:

- Só ícones, sem nomes ao lado e sem o quadrado atrás dos aplicativos abertos. O nome aparece na dica.
- Uma bolinha branca, centralizada sob o ícone, marca os aplicativos abertos, inclusive minimizados.
- A primeira dica de cada ícone aparecia no topo da tela; agora nasce acima da dock.
- A opção `labels` de `Shell.conf` deixou de existir. Se estiver no arquivo, é ignorada.

Testes: cliques de mouse em todos os botões da barra, dicas e indicadores da dock.

## 0.1.0 (2026-12-25)

Primeira versão.

- Barra superior de 28 px com lançador, bandeja, rede, som, brilho, bateria e energia, notificações e calendário.
- Dock flutuante com aplicativos fixados e em execução, reordenação e ocultação inteligente.
- Lançador com pesquisa para aplicativos DEB, Flatpak e AppImage integrados ao sistema.
- Servidor de notificações com "Não perturbe".
- Sessão "Perspicio Shell" independente no SDDM. O Plasma não é alterado.
