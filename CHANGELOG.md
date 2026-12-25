# Mudanças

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
