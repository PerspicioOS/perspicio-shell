# Etapa 5 — revisão visual ui2 e tema de login experimental

## Bloqueio

- Botões de troca de usuário, suspensão e hibernação (quando suportada) usam
  ícone e legenda em cartões arredondados, como o painel de energia.
- A interface continua dentro do KScreenLocker e respeita as capacidades
  nativas. Nenhuma ação nova é permitida.
- Bloqueio manual, bloqueio automático e retomada da suspensão usam o mesmo
  tema quando a sessão Perspicio está selecionada e a política KDE exige senha.
- O KDE Plasma continua com sua tela de bloqueio original.
- O executável da versão teste5 foi preservado byte a byte; o sufixo do
  pacote é uma revisão de interface QML, não uma recompilação C++.

## SDDM opcional (0.1.0~teste2)

A pasta sddm-theme contém um pacote separado (identificador perspicio-login; não sobrescreve o tema perspicio instalado pelo pacote perspicio-branding), de arquitetura independente,
usando Qt6 e os modelos de sessão do SDDM. Ele instala somente arquivos do
tema. Não modifica o SDDM, PAM, autologin, configuração de tema ou serviço.

O campo de usuário é editável; a seleção discreta na parte inferior contém
as sessões reconhecidas pelo SDDM, respeitando a última seleção conhecida.
A senha não é persistida pelo tema, é enviada apenas pela API nativa.
A UI não autentica nem inicia sessões diretamente. Os botões de energia
dependem das capacidades do SDDM e não têm ações automáticas.

O papel de parede vem somente de uma imagem local configurada ou do
diretório global Perspicio-Dark, quando instalado. Caso contrário, aparece
um gradiente azul. Para escolher imagem local legível pelo usuário sddm,
use theme.conf.user ao lado de theme.conf:
    
    [General]
    background=/usr/share/wallpapers/.../imagem.jpg

Não use imagem da sua pasta pessoal ou cópias de tela. O tema é global ao
SDDM, mas não altera os temas de bloqueio das demais sessões.

## Teste e recuperação

Antes de qualquer ativação real, sem sudo, execute:

    sddm-greeter-qt6 --test-mode --theme /usr/share/sddm/themes/perspicio-login

Teste com dados fictícios, não com sua senha real. Não clique em desligar,
reiniciar ou suspender na prévia. Feche a janela quando terminar.

Ative somente após validação visual: preferencialmente na configuração
de Tela de login (SDDM) do KDE. Anote o tema anterior, mantenha o Plasma e
a possibilidade de usar um TTY (Ctrl+Alt+F3). Não reinicie o serviço SDDM
durante uma sessão com trabalhos abertos. Se houver falha, restaure o
tema anterior pela configuração ou remova a configuração adicional criada
pelo usuário para selecionar Perspicio e reinicie após salvar os trabalhos.
A instalação do tema por si só não substitui o tema atual.

## Verificações deste pacote

- Runtime Qt 6.8.2, renderização offscreen: tema SDDM carregado com API e
  modelos simulados; seleção inicial e escolha de outra sessão,
  supressão de envio duplicado, limpeza e falha de login simulada.
- LockView carregada no runtime Qt6 com Perspicio.UI simulada: visibilidade
  condicionada e sinais de troca/suspensão, limpeza do texto antes das ações.
- Testes estáticos e de sessão simulada da Shell.
- Não foram executados SDDM real, PAM, KScreenLocker real, testes Qt C++
  recompilados, sessão Wayland física ou medições de memória.
- As fontes incluem um novo teste C++ para os botões do bloqueio (não
  compilado aqui) e um QML de teste do tema com modelos e métodos fictícios.
