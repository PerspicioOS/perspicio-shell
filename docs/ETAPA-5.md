# Perspicio Shell 0.2.0~teste5 — Etapa 5: tela de bloqueio

Base: teste4 aprovada. C++17, Qt 6.8, QML, Perspicio UI 0.1.5,
Debian 13 amd64, MIT. O lançador, dock, barra, bateria, painel de energia,
serviços e atalhos aprovados permanecem inalterados. Não foi criado um
login/SDDM próprio nem implementada uma etapa posterior.

## Arquitetura e segurança

- O pacote QML separado `org.perspicioos.shell.lockscreen` usa a API 2
  Plasma/Shell do KScreenLocker 6.3.5. O KWin continua a efetuar o bloqueio
  real, proteger a entrada e todas as telas, e executar o greeter existente.
  O backend nativo controla PAM, as modalidades de autenticação, a política
  de bloqueio, o tempo de graça e o sucesso/falha. O tema não chama PAM
  diretamente, não tem um mecanismo alternativo de desbloqueio, não
  inicia um processo residente e não altera nenhuma política de segurança.
- A interface só solicita a saída QML após a confirmação do autenticador
  nativo; o próprio greeter também verifica essa condição. A autenticação
  sem interação exige uma ação de desbloqueio explícita quando o backend
  não apresentou nenhum desafio. Resposta somente ao último desafio,
  espera das respostas de PAM, atraso de nova tentativa, mensagem de erro,
  limpeza do campo após envio, falha, perda de foco da janela e suspensão.
  A senha não é salva, registrada ou enviada a outro processo da Shell;
  a resposta é fornecida somente à API de autenticação do greeter.
  Não há promessa de apagamento físico de todas as cópias internas
  temporárias de strings do Qt/PAM. Não sincronizamos o texto da senha
  entre monitores; ao trocar de tela, digite novamente.
- O cartão central usa GlassPanel, GlassTextField, ToolbarButton e PillButton,
  tema claro/escuro, avatar local (ou inicial), campo mascarado, revelação
  explícita, Enter, Tab, Esc para limpar, mensagens PT/EN, indicação de Caps
  Lock e opções condicionais do KDE: teclado virtual/layout, troca de
  usuário, suspensão/hibernação. Relógio configurado, bateria, OSD e mídia
  são reutilizados do desktop instalado quando disponíveis e cabem na tela.
  Não há captura de janelas/desfoque da área de trabalho: o KScreenLocker
  fornece o papel de parede do bloqueio e o tema o escurece. Fundo estático
  próprio de reserva quando não houver wallpaper. Imagem de perfil limitada
  a 96x96 e sem cache QML.
- O script da sessão guarda e restaura PLASMA_DEFAULT_SHELL junto das
  variáveis existentes; só altera o ambiente do systemd do usuário, nunca
  o ambiente D-Bus de ativação para essa variável nem plasmashellrc,
  kdeglobals, kscreenlockerrc ou PAM. O KScreenLocker usa a variável como
  padrão **quando não há outro ShellPackage explícito** em plasmashellrc.
  Se houver escolha explícita, ela tem precedência, sem ser alterada.
  A sessão KDE Plasma permanece como alternativa de recuperação.
  A seleção do tema não é aplicada ao atualizar o pacote enquanto a sessão
  está aberta: é necessário sair e voltar à sessão Perspicio.
  Se o tema estiver ausente/incompatível ou não carregar, o greeter
  implementa o fallback de bloqueio nativo. Uma falha abrupta (SIGKILL)
  no script de sessão pode impedir a restauração do ambiente, tal como
  na versão anterior; finalizar a sessão do usuário ou reiniciar limpa
  esse ambiente. Não criamos configurações globais ou substituímos binários
  do KDE.
- APIs conferidas no código fonte do Debian 13:
  https://sources.debian.org/src/kscreenlocker/6.3.5-1/settings/shell_integration.cpp
  https://sources.debian.org/src/kscreenlocker/6.3.5-1/greeter/greeterapp.cpp/
  https://sources.debian.org/src/kscreenlocker/6.3.5-1/greeter/pamauthenticators.h
  A seleção `--shell` de testes do greeter não é usada em produção.

## Testes automatizados

- Compilação Release na SDK Debian 13, Qt 6.8.2, C++17.
- Qt Test usa somente autenticador simulado, sem bloquear, desbloquear,
  suspender ou alterar a sessão real, e módulos nativos simulados no
  teste do ponto de entrada. 12 resultados aprovados, incluindo setup/cleanup:
  tempo de graça, resposta somente quando solicitado, bloqueio de resposta
  duplicada, senha incorreta/repetição, senha correta simulada, confirmação
  de sucesso sem desafio, múltiplos desafios, teclado, limpeza, modalidade
  não interativa, vínculo real da interface QML com o contexto simulado
  do greeter, tema escuro e português, 320x240, 1366x768, 2560x1440.
  Os temas claro/escuro foram inspecionados via renderização offscreen.
- CTest: 11/16 grupos aprovados. Os cinco grupos D-Bus apps, notifications,
  system, network e tray não iniciaram neste ambiente (socket Unix
  proibido). Subconjuntos locais apps, system, network e tray passaram
  separadamente (24 resultados), sem executar operações reais.
  Total medido: 143 resultados Qt Test aprovados,
  incluindo setup/cleanup, e um caso anterior ignorado intencionalmente.
  Testes estáticos e de sessão simulada verificam que não há alterações
  dos arquivos de configuração, e que a variável do tema é guardada,
  separada da ativação D-Bus e restaurada.
- Limitações: não foi possível executar o greeter nativo completo, KWin
  Wayland real, PAM real, suspensão/retomada, múltiplos monitores, biometria
  ou troca de usuário neste ambiente. A validação real em Debian 13 é
  indispensável antes da versão estável. Sem números inventados de PSS/CPU:
  a interface de bloqueio não é criada na Shell em repouso, mas o custo do
  greeter enquanto bloqueado deve ser medido no computador ou VM.
  A dependência Plasma continua necessária nesta etapa de transição:
  libkscreenlocker6, plasma-desktop-data e QtQuick.Layouts foram explicitadas
  no pacote (componentes já presentes em uma instalação normal Plasma).
  As demais dependências permanecem.

## Validação física recomendada

1. Guarde o trabalho e teste inicialmente na VM permanente do Debian 13
   ou em uma sessão sem documentos abertos. Mantenha o Plasma instalado.
2. Instale o .deb teste5 com apt, saia da sessão e escolha Perspicio Shell.
3. Bloqueie pelo painel de energia e compare com a aparência aprovada.
   Verifique que o papel de parede é o do bloqueio nativo, não a imagem
   de uma área de trabalho com janelas abertas.
4. Digite uma senha incorreta; confirme que a área de trabalho permanece
   inacessível. Aguarde o aviso e tente novamente com a senha correta.
5. Teste o atalho habitual Meta+L, o bloqueio automático, Enter/Tab/Esc,
   o teclado virtual e o layout caso estejam disponíveis; teste em dois
   monitores se possível. Suspensão/retomada deve respeitar a política KDE.
6. Volte ao Plasma e confirme que a tela de bloqueio original permanece.
7. Use o Pulse para comparar PSS da Shell após vários bloqueios/desbloqueios
   nas mesmas condições da teste4. O greeter é um processo separado.
8. Se aparecer o bloqueador anterior, verifique sem alterar:
   `kreadconfig6 --file plasmashellrc --group Shell --key ShellPackage`.
   Uma escolha explícita tem precedência; não a removemos automaticamente.
9. Se houver problema, retorne à sessão Plasma e reinstale a teste4 a
   partir de lá, com `sudo apt install --allow-downgrades ./perspicio-shell_0.2.0~teste4_amd64.deb`.
   Saia/entre novamente para retomar o tema original. Se a sessão estiver
   inacessível, use a recuperação do sistema/Plasma, não substitua o PAM.

Sem publicação, push ou modificação do GitHub.
