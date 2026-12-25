# Propostas para a Perspicio UI

Nada aqui foi aplicado: a biblioteca 0.1.4 é usada como está, pelo pacote oficial. São pontos encontrados ao
construir a shell, para uma versão futura e com a sua aprovação.

## 1. Correção: aplicativos abrem sem desfoque no Wayland

**O que acontece.** Com o pacote oficial 0.1.4, o Fine 0.1.6 e o PCalc 0.1.1 abriram com o fundo a 95%, sem
desfoque. Ao maximizar a janela, o desfoque apareceu.

**Causa.** Em `src/windowblur.cpp`, `apply()` pergunta `KWindowEffects::isEffectAvailable(BlurBehind)` 40 ms
depois de a janela abrir. No Wayland, a primeira pergunta só faz o KF6 procurar a interface do KWin, e a
resposta dela é sempre "não". A `WindowBlur` guarda esse "não" e só pergunta de novo quando a janela muda de
tamanho ou de estado.

**Correção sugerida.** Fazer essa primeira pergunta no construtor. Quando `apply()` rodar, a resposta já é a certa:

```cpp
#ifdef HAVE_KWINDOWSYSTEM
    KWindowEffects::isEffectAvailable(KWindowEffects::Effect::BlurBehind);
#endif
```

Para conferir no seu computador: abra o Fine sobre o papel de parede, maximize e restaure. Se o fundo mudar, é isso.
A shell não é afetada: ela faz a primeira pergunta em `src/main.cpp`, antes de criar as janelas.

**No mesmo lugar, um segundo detalhe.** No Wayland, a região passada ao KWin só vale no próximo quadro da janela. Uma
janela parada pode ficar com o desfoque da medida anterior até algo nela mudar. Um `m_window->requestUpdate()` depois de
`enableBlurBehind` deve bastar nos aplicativos que desenham por OpenGL. A shell desenha por software e resolve isso em
`ShellControl::prepare`.

## 2. Componentes que faltam

Estão em `qml/controls`, com as medidas e cores do `Theme`, e devem sair daqui quando a biblioteca os tiver.

| Na shell | Situação na biblioteca | Proposta |
|---|---|---|
| `SettingSwitch` | Proposta `ProposalSwitch` da Gallery; cópia idêntica à da PStore | Aprovar e incluir |
| `Tip` | Proposta `ProposalToolTip` da Gallery; mesma aparência do PShot | Aprovar, com a opção de abrir em janela própria (`popupType: Popup.Window`) |
| `IconButton` e `Glyph` | O `ToolbarButton` só aceita ícones de texto. PStore, Pulse e PShot têm versões próprias | `ToolbarButton` com `iconName`, usando o provedor `perspicio-icon`, hoje interno |
| `PanelRow` | O `SidebarItem` só aceita imagens, não ícones de traço | `SidebarItem` com `iconName` |
| `LevelRow` | Não existe | Avaliar se outro aplicativo vai precisar (ícone, `GlassSlider` e porcentagem) |

## 3. Janelas flutuantes de sistema

A `GlassWindow` funcionou sem mudanças para a dock, os painéis, o lançador e os avisos, com `resizable: false`.
Só a barra superior não a usa, porque o raio é fixo em 18 e a barra precisa de cantos retos. Uma propriedade
`cornerRadius` ajustável resolveria.

`Theme.blur` é global, como `docs/COMPOSITOR.md` já registra. A shell é o primeiro programa com várias janelas; como
o KWin liga o desfoque para todas ou para nenhuma, não houve problema.
