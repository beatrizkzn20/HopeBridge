# HopeBridge em um unico executavel para Windows

O projeto inclui um empacotador para gerar `dist/HopeBridge.exe`. O arquivo `.exe` final ainda deve ser gerado no Windows com o script fornecido; este ambiente Linux nao tem o GTK 3 UCRT64 nem o toolchain do MSYS2 para validar o empacotamento final. O executavel final incorpora um ZIP contendo o runtime GTK, a aplicacao, os plugins de imagem e a base inicial. Ao ser aberto, ele extrai o runtime em `%LOCALAPPDATA%\HopeBridge\package` e inicializa os dados de cada usuario em `%LOCALAPPDATA%\HopeBridge\data`.

## Gerar o executavel

1. Abra esta pasta do projeto no Windows que possui MSYS2 UCRT64 instalado e os pacotes GTK 3, SQLite e GCC.
2. Dê dois cliques em `CRIAR_HOPEBRIDGE_UNICO.bat`.
3. Aguarde a compilacao e o empacotamento.
4. O resultado sera `dist\HopeBridge.exe`. Esse e o arquivo unico a ser entregue para outros computadores Windows.

O aplicativo GTK interno também é compilado com `-mwindows`, assim como o lançador. Isso faz o Windows iniciar ambos como aplicativos gráficos, sem abrir uma janela de console/CMD para o usuário final. O terminal pode aparecer normalmente durante a geração do executável pelo `.bat`, apenas no computador de quem compila.

A logo do HopeBridge fica incorporada como ícone do arquivo `.exe`. O processo gera `assets/hopebridge.ico` (multi-resolução, com transparência) a partir de `assets/hopebridge_logo.png`, e usa `windres` para incluir o recurso de ícone no lançador Windows. O ícone da janela da aplicação também já é carregado a partir do PNG no início do programa.

Pacotes necessarios no MSYS2 UCRT64:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-gtk3 mingw-w64-ucrt-x86_64-sqlite3 mingw-w64-ucrt-x86_64-pkg-config
```

O script encontra as DLLs carregadas pelo executavel e plugins de imagem, e inclui as DLLs e recursos GTK necessarios no payload. Requer PowerShell do Windows (incluido em Windows 10/11) para montar/extrair o pacote.

## Persistencia e dados iniciais

- O payload inclui a base `sistema.db` atual, logo e fotos que acompanham a versao distribuida.
- Na primeira execucao de cada usuario, os dados iniciais sao copiados para `%LOCALAPPDATA%\HopeBridge\data`.
- A aplicacao usa a variavel `HOPEBRIDGE_DATA_DIR` definida pelo lancador para manter banco, fotos e logo na pasta de dados gravavel.
- Nas execucoes seguintes o banco nao e copiado novamente. Cadastros, edicoes, fotos e doacoes do usuario sao mantidos.
- Em computadores diferentes, cada usuario comeca com sua propria copia dos dados iniciais; nao existe sincronizacao entre computadores.
- Para comecar do zero nesse computador, feche o aplicativo e remova `%LOCALAPPDATA%\HopeBridge\data` (isso apaga dados desse usuario; faca backup antes).
- Para atualizar o runtime com uma nova versao do executavel, execute o novo arquivo; o hash da versao faz o lancador instalar o novo runtime sem substituir a pasta `data`.

## Limitacoes

Este empacotador foi preparado para Windows 10/11 x64 com MSYS2 UCRT64. O arquivo final so pode ser validado de verdade depois de ser gerado e aberto no Windows com GTK 3 instalado no computador de compilacao. O computador que recebe o `HopeBridge.exe` nao precisa ter MSYS2, GTK, SQLite ou VS Code.

O aplicativo continua sendo local: os dados pertencem ao perfil do Windows em que foram criados. Para compartilhar cadastros entre computadores seria preciso adicionar um servidor/banco centralizado.
