# Codin

Editor de código nativo e portátil para Windows, escrito em C com a API Win32.
Inspirado no DCode clássico: um único `.exe`, sem instalação, com interface nativa do Windows.

## Recursos

- Executável único (`Codin.exe`), sem instalador e sem dependências externas (só a `Msftedit.dll` do Windows).
- Configuração portátil em `codin.ini`, criado ao lado do executável.
- Abas no topo do editor: vários arquivos abertos ao mesmo tempo, cada um com seu próprio histórico de desfazer, seleção e estado.
  Clique na aba para trocar, no × para fechar, no + para abrir uma nova aba. Use Ctrl+W, Ctrl+Tab e Ctrl+Shift+Tab.
  A aba mostra um `*` quando o arquivo tem alterações não salvas.
- Realce de sintaxe para C, C++, C#, Java, D, JavaScript/TypeScript, Go, Rust, Python, JSON, XML/HTML, Lua, INI/TOML e Shell.
- Escolha de sintaxe por aba em Exibir > Sintaxe: dá para escolher a linguagem (ou Automático pela extensão) antes de salvar o arquivo.
  A linguagem atual aparece na barra de status.
- Números de linha com a linha atual em destaque.
- Árvore de arquivos nativa no painel esquerdo, com botões +/− quadrados, linhas pontilhadas e ícones do sistema.
  Pastas são carregadas ao expandir; clique em um arquivo para abrir; clique duplo ou Enter expande pastas e abre arquivos.
  O painel é redimensionável (arraste o divisor), pode ser ocultado e atualizado com F5.
- Abrir pasta na árvore pelo menu Arquivo > Abrir pasta... (ou arrastando uma pasta para a janela).
- Localizar e substituir (diferenciar maiúsculas, palavra inteira, ao redor).
- Ir para a linha.
- Desfazer/refazer, recortar, copiar, colar, selecionar tudo.
- Auto-indentação ao pressionar Enter (aumenta após `{` ou `:`).
- Tab insere espaços; tamanho da tabulação configurável (1 a 16).
- Fonte configurável (diálogo nativo de fontes, somente fontes de largura fixa).
- Arquivos recentes e arrastar e soltar arquivos na janela.
- Abre arquivos por linha de comando (`Codin.exe arquivo.c`).
- Detecção de codificação na abertura: UTF-8 (com ou sem BOM), UTF-16 LE/BE e ANSI.
- Preserva o tipo de quebra de linha do arquivo (CRLF, LF ou CR).

## Atalhos

| Tecla | Ação |
|---|---|
| Ctrl+N | Novo |
| Ctrl+O | Abrir |
| Ctrl+S | Salvar |
| Ctrl+Shift+S | Salvar como |
| Ctrl+W | Fechar a aba atual |
| Ctrl+Tab / Ctrl+Shift+Tab | Próxima aba / aba anterior |
| Ctrl+Z / Ctrl+Y | Desfazer / Refazer |
| Ctrl+X / Ctrl+C / Ctrl+V | Recortar / Copiar / Colar |
| Ctrl+A | Selecionar tudo |
| Ctrl+F | Localizar |
| Ctrl+H | Substituir |
| F3 | Localizar próxima |
| Ctrl+G | Ir para a linha |
| F5 | Atualizar a árvore de arquivos |
| Tab | Insere espaços até a próxima tabulação |

Nos diálogos de localizar/substituir: Enter localiza a próxima, Esc fecha,
Alt+L (Localizar próxima), Alt+S (Substituir), Alt+T (Substituir tudo) e Alt+F (Fechar).

## Compilar

Compilação cruzada no Linux (MinGW-w64):

```sh
make            # gera build/Codin.exe
make clean
```

No Windows, com o MinGW-w64 (gcc e windres) no PATH:

```bat
build.bat
```

## Como é feito

- `src/main.c` – janela principal, menus, barra de status, diálogos, arquivos, busca, margem de números de linha e configuração.
- `src/tree.c` – painel da árvore de arquivos (tree view nativo, ícones do sistema, divisória redimensionável).
- `src/syntax.c` – realce de sintaxe (aplica cores ao RichEdit por intervalos de texto).
- `src/config.c` – leitura e gravação do `codin.ini` em UTF-8.
- `src/app.rc`, `src/resource.h`, `src/app.manifest`, `docs/codin.ico` – menus, atalhos, diálogos, versão, ícone do aplicativo, estilos visuais (Common Controls 6) e DPI.

## Limitações conhecidas

- Sem busca por expressão regular.
- Sem divisão de janela; no máximo 24 abas por janela.
- A árvore de arquivos não mostra arquivos nem pastas ocultos ou do sistema, ignora atalhos de pasta e só é atualizada com F5.
- O realce é aplicado ao documento inteiro (limitado a 400 mil caracteres); arquivos maiores abrem sem cores.
- Arquivos em ANSI são convertidos e salvos como UTF-8.
- Tema claro fixo; só a fonte e a tabulação são configuráveis.
- Sem monitoramento de alterações feitas por outro programa no mesmo arquivo.
