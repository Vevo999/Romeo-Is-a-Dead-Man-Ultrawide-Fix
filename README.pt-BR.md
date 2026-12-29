![Romeo Is a Dead Man Ultrawide Fix](assets/cover.jpg)

# Romeo Is a Dead Man Ultrawide Fix

[English](README.md) | **Português**

Faz *Romeo Is a Dead Man* preencher telas 21:9 e 32:9, com o HUD e os menus na proporção correta.

## ⬇️ [Baixar RomeoUltrawide.zip](https://github.com/Vevo999/Romeo-Is-a-Dead-Man-Ultrawide-Fix/raw/main/download/RomeoUltrawide.zip)

Para a versão Steam no Windows, versão **1.5.1** do jogo. A instalação tem [4 passos](#instalação).

> **Situação:** o fix roda no jogo real em 3440x1440 (21:9). Menus, cutscenes e HUD foram conferidos nela. 32:9 e o jogo completo não foram testados. Se algo aparecer errado, [abra uma issue](https://github.com/Vevo999/Romeo-Is-a-Dead-Man-Ultrawide-Fix/issues).

## O que foi corrigido

| | Jogo original | Com o fix |
| --- | --- | --- |
| **Imagem durante o jogo** | Barras pretas nas laterais | Preenche a tela inteira |
| **Campo de visão** | Pode cortar em cima e embaixo ao tirar as barras | Mantém a altura completa e mostra mais nas laterais |
| **Cutscenes em tempo real** | Barras pretas | Preenchem a tela sem esticar, inclusive logo após um corte de câmera |
| **Cutscenes em vídeo** | 16:9 | Aparecem inteiras, sem cortar nem esticar. As laterais ficam pretas |
| **HUD** | Esticado e fora do lugar sem as barras | Vida, armas e avisos vão para as bordas reais da tela, no tamanho original |
| **Números de dano e marcadores** | Aparecem longe do inimigo | Ficam onde o jogo os coloca, na área 16:9 |
| **Menus** | Esticados | Mantêm a proporção, e os fundos de tela cheia são ampliados até as bordas |
| **Fades e barras de cinema** | Cobrem só o meio da tela | Cobrem a tela inteira |
| **Menu de pausa, pausa das cutscenes e opções** | O fundo para antes das bordas | O fundo vai até as bordas |
| **Partes 2D na nave** | Feitas só para 16:9 | Continuam em 16:9 de propósito, porque o cenário acaba ali |

### Novidades desta versão

- **HUD nas bordas reais da tela.** Vida, armas e avisos usam a largura toda da tela.
- **Os fundos dos menus vão até as bordas**, sem esticar.
- **As cutscenes em vídeo aparecem inteiras**, com laterais pretas e sem cortar nada.
- **Sem barras pretas nos cortes de câmera** das cutscenes em tempo real.
- **Funciona na versão 1.5.1 do jogo.** O fix anterior, que serviu de base, só funcionava na 1.4.2.
- **Encontra o código do jogo sozinho.** Não usa endereços fixos, então atualizações pequenas do jogo podem não quebrar o fix. Se uma atualização mudar demais, ele se desliga e o jogo roda normalmente.
- **O campo de visão vale para todas as câmeras.** Antes, as câmeras com a configuração padrão do jogo eram ignoradas.
- **Mais leve.** Não percorre mais todos os objetos do jogo a cada quadro e só altera o que precisa.
- **Corrigido um vazamento de memória** que crescia com menus e HUD na tela.
- **Não faz nada em telas 16:9.**
- **Arquivo de configuração e log**, para desligar partes e achar problemas.

## Instalação

1. **Remova fixes ultrawide antigos.** Veja [a lista abaixo](#remova-os-fixes-antigos-antes).
2. **Abra a pasta do jogo.** Na Steam, clique com o botão direito no jogo e escolha **Gerenciar > Explorar arquivos locais**.
3. **Extraia o `RomeoUltrawide.zip` ali.** Aceite mesclar a pasta `SevGame` e substituir o `winmm.dll`, se o Windows perguntar.
4. **Abra o jogo** e escolha a resolução do seu monitor nas opções.

A pasta deve ficar assim:

```
ROMEO IS A DEAD MAN\SevGame\Binaries\Win64\
  SevGame-Win64-Shipping.exe    o jogo, sem alteração
  RomeoUltrawide.asi            o fix
  RomeoUltrawide.ini            configurações
  winmm.dll                     carrega o fix
```

**Funcionou?** Depois de abrir o jogo, abra o `RomeoUltrawide.log` nessa pasta. Ele deve conter `Ready. The fix is active.`

### Remova os fixes antigos antes

Dois fixes ao mesmo tempo atrapalham um ao outro. Em `SevGame\Binaries\Win64`, apague estes arquivos, se existirem:

- `SUWSF.asi` e `SUWSF.ini`
- `RIADMW_SomeUIFixes.asi`

### Linux e Steam Deck

Não testado. Coloque isto nas opções de inicialização do jogo para o fix carregar:

```
WINEDLLOVERRIDES="winmm=n,b" %command%
```

## Configurações

Edite o `RomeoUltrawide.ini` e reinicie o jogo.

| Opção | O que faz |
| --- | --- |
| `[General] Enabled` | `0` desliga o fix inteiro |
| `[Camera] Enabled` | `0` deixa a imagem como no jogo original |
| `[Interface] Enabled` | `0` deixa o HUD e os menus como no jogo original |
| `[Interface] FullWidth` | Telas que devem cobrir o monitor inteiro |
| `[Interface] Ignore` | Telas em que o fix não deve mexer |
| `[Interface] Backgrounds` | `0` deixa os fundos dos menus em 16:9 |
| `[Interface] BackgroundNames` | Palavras que identificam um fundo pelo nome da imagem |
| `[HUD] Edges` | Quanto o HUD vai para as bordas da tela: `100` até o fim, `50` metade, `0` fica na área 16:9 central |
| `[HUD] Keep` | Partes do HUD que ficam no lugar, como a mira e os marcadores de inimigos |
| `[Video] MaxZoom` | `100` nunca esconde nada. `135` preenche 21:9, mas esconde o topo e a base do vídeo |
| `[General] LogWidgets` | `1` escreve o nome de cada tela no log |
| `[General] ScanPerFrame` | Menor é mais leve. Maior corrige telas novas mais rápido |

**Um menu ficou errado?** Use `LogWidgets=1`, abra esse menu e procure o nome dele no log. Depois, experimente colocar o nome em `FullWidth` ou `Ignore`.

## Desinstalar

Apague `RomeoUltrawide.asi`, `RomeoUltrawide.ini`, `RomeoUltrawide.log` e `RomeoUltrawide-LICENSE.txt` de `SevGame\Binaries\Win64`. Apague também o `winmm.dll`, a não ser que outro mod o use.

## Problemas comuns

- **Não existe arquivo de log:** o fix não carregou. Confira se `winmm.dll` e `RomeoUltrawide.asi` estão em `SevGame\Binaries\Win64` e se o antivírus não os removeu.
- **O log diz "The fix stays off":** uma atualização mudou o código do jogo. Abra uma issue com o log.
- **O Windows ou o antivírus mostra um aviso:** os arquivos não têm assinatura digital paga e alteram o jogo na memória. O código completo do fix está em [src](src), e a soma de verificação está em [SHA256SUMS.txt](download/SHA256SUMS.txt).
- **Outra coisa ficou errada:** abra uma issue com uma captura de tela, a sua resolução e o log.

## Limites conhecidos

- Os fundos dos menus são ampliados, então as bordas de cima e de baixo deles saem da tela. Textos, botões e figuras na frente não são afetados.
- Uma tela nova pode levar alguns quadros para ser corrigida.
- O modo foto, adicionado depois da versão 1.4.2, segue as regras gerais e não tem tratamento próprio.

## Para desenvolvedores

Rode `./build.sh` com o mingw-w64. Ele cria o `download/RomeoUltrawide.zip` e dois programas de teste em `dist/tests`:

- `mock.exe` roda o fix com objetos do jogo simulados.
- `resolve.exe <SevGame-Win64-Shipping.exe>` confere, sem abrir o jogo, se o fix encontra o que precisa em uma versão do jogo.

## Licença

[MIT](LICENSE). Este projeto inclui trabalho de outros projetos MIT, e os avisos deles estão em [LICENSE](LICENSE) e [licenses](licenses). Projeto de fã, não oficial. O jogo e a arte da capa pertencem aos seus donos.
