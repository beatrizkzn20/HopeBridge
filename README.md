# Plataforma de Doações para ONGs

Projeto em **C**, com interface gráfica em **GTK 3** e persistência em **SQLite**. A aplicação permite criar contas de ONGs e doadores, autenticar usuários, explorar organizações, registrar contribuições e consultar histórico e indicadores calculados a partir dos dados salvos.

## Tecnologias e requisitos

- GCC pelo MSYS2 UCRT64
- GTK 3
- SQLite 3
- GLib/GIO (instalados como dependências do GTK)

Instale pelo terminal **MSYS2 UCRT64**:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-gtk3 mingw-w64-ucrt-x86_64-sqlite3 mingw-w64-ucrt-x86_64-pkg-config
```

## Como compilar e executar no Windows

1. Abra esta pasta no VS Code.
2. Use `Ctrl+Shift+B` e escolha **Compilar Projeto Modularizado** (ou execute a tarefa pelo menu Terminal → Executar Tarefa).
3. No terminal, execute `./main.exe`.
4. Em modo de desenvolvimento, `sistema.db`, `assets/` e `fotos/` ficam ao lado do executável; no pacote de arquivo único, os dados mutáveis ficam em `%LOCALAPPDATA%\HopeBridge\data`.

Comando equivalente no terminal MSYS2 UCRT64:

```bash
gcc -g -Wall main.c src/*.c -o main.exe $(pkg-config --cflags --libs gtk+-3.0 sqlite3) -lm -lbcrypt
```

## Funcionalidades

### Acesso e cadastro

- Tela pública inicial com opções de login e registro.
- Login por e-mail e senha; o sistema determina o perfil salvo da conta.
- Cadastro de ONG e de doador em formulários separados, com controles independentes para revelar cada campo de senha. A confirmação de senha da ONG é verificada ao concluir o cadastro, sem exibir um item visual separado para “senhas iguais”.
- Validações preservadas nos formulários existentes. CPF e CNPJ são validados por formato, caracteres numéricos e quantidade de dígitos, sem cálculo dos dígitos verificadores.
- Cadastro da ONG organizado em cinco abas (informações gerais, endereço, história/missão, dados bancários e fotos), com miniaturas das imagens selecionadas e navegação que preserva os campos.
- Senhas armazenadas como hash PBKDF2-HMAC-SHA-256; nunca são salvas em texto puro.
- E-mail exclusivo entre os dois tipos de conta.

### Área da ONG

- Painel com quantidade de doações registradas e total arrecadado registrado.
- Consulta dos dados institucionais e imagens em cartões visuais separados por seção; a área é intitulada **Dados da ONG**.
- Edição do cadastro, troca opcional de senha e substituição de 2 a 10 imagens.
- Lista visual de cartões das doações destinadas à ONG, sem revelar a identidade de doadores anônimos; cada registro informa data, valor, tipo e meio de pagamento.
- Relatórios com cartões de indicadores e barras visuais: total registrado, quantidade, média por doação, doações anônimas (quantidade e percentual), doações por Pix (quantidade e percentual) e por cartão.
- O painel e os relatórios consultam apenas registros da ONG autenticada.

### Área do doador

- Painel com quantidade de contribuições registradas e total doado.
- Exploração e busca de ONGs, seus detalhes e fotos.
- Registro de doações para uma ONG selecionada, como pessoa física, pessoa jurídica ou anônimo, via Pix ou cartão, com opção de doação identificada ou anônima.
- Histórico persistente das próprias contribuições em cartões visuais, com ONG destinatária, data, valor, tipo de contribuição e método escolhido.
- Edição de nome e e-mail e alteração de senha com verificação da senha atual.
- O anonimato é respeitado na lista que a ONG consulta; o doador continua vendo sua contribuição no próprio histórico.

## Importante sobre pagamentos

A plataforma mantém o registro da contribuição, do método escolhido e do histórico associado às contas. Nenhum dado de cartão é solicitado no formulário atual.

## Banco de dados e migrações

Os registros ficam em `sistema.db`. A inicialização não apaga contas, organizações nem doações. A coluna de tipo de doador nas doações é adicionada de forma aditiva a bancos que ainda não a possuem, preservando os dados anteriores.

## Testes automatizados

A tarefa **Compilar e Executar Testes** compila e executa `testes/testes.c`, que verifica validações, cadastro e login, doações, consultas estruturadas para cartões, indicadores, anonimato, edição de perfis e persistência SQLite. A saída também fica em `evidencias_testes.txt`. Os testes executados após as alterações tiveram **29/29 aprovações**.

Comando equivalente:

```bash
gcc -O2 -Wall testes/testes.c src/indicadores.c src/validacao.c src/seguranca.c src/db.c -o testes.exe -lsqlite3 -lm -lbcrypt && ./testes.exe | tee evidencias_testes.txt
```

## Organização dos arquivos

- `main.c`: inicialização GTK, tema visual e conexão com o banco.
- `src/tela_inicio.c`: navegação pública e criação das telas.
- `src/login.c`: login unificado e seleção automática do perfil persistido.
- `src/cad_ong.c` / `src/cad_doador.c`: formulários de cadastro e validação.
- `src/home_ong.c`: painel, perfil, edição, doações e indicadores da ONG.
- `src/home_doador.c`: painel, exploração, doação, histórico e perfil do doador.
- `src/db.c` / `src/db.h`: camada SQLite, autenticação, persistência e consultas.
- `src/seguranca.c`: hash e verificação de senhas.
- `src/validacao.c`: validações de campos e valores.
- `docs/FLUXOGRAMAS.md`: fluxogramas do sistema.

## Limitações

- Não há gateway de pagamento real.
- A listagem mostra até 100 ONGs por consulta e até 500 registros por consulta no histórico e nas listas de doações.
- Endereço da ONG é armazenado no campo de endereço completo já existente; informe rua, número, complemento, bairro, cidade e estado nesse campo.

## Base de demonstração com cadastros

Esta versão inclui um `sistema.db` preparado para apresentação, com 6 ONGs, 3 doadores, 12 fotos associadas às organizações e 24 doações distribuídas entre agosto, setembro e outubro de 2026. Cada ONG possui quatro registros: Pix identificado, Pix anônimo, cartão identificado e cartão anônimo; há oito doações em cada mês. As descrições das ONGs ficam entre 1.400 e 1.500 caracteres. As credenciais estão no arquivo `CREDENCIAIS_DEMO.txt`.

**Atenção:** esta base de demonstração substitui os cadastros anteriores incluídos no pacote. Faça uma cópia do seu `sistema.db` atual antes de substituir arquivos na sua pasta de trabalho.

## Distribuir como um unico executavel para Windows

Para gerar um `HopeBridge.exe` autocontido (com o runtime GTK e os dados iniciais incorporados), use `CRIAR_HOPEBRIDGE_UNICO.bat` no Windows que tem MSYS2 UCRT64 e GTK 3 instalados. O arquivo final sera criado em `dist\HopeBridge.exe`; a logo `assets/hopebridge_logo.png` e convertida para `assets/hopebridge.ico` e incorporada ao icone do executavel por meio do recurso Windows compilado com `windres`. Copie apenas esse executavel para o outro computador.

Na primeira execucao, o lancador extrai os componentes internos para `%LOCALAPPDATA%\HopeBridge\package` e copia o banco de demonstracao, a logo e as fotos para `%LOCALAPPDATA%\HopeBridge\data`. O codigo usa `HOPEBRIDGE_DATA_DIR` quando definido pelo lancador; ao rodar no modo de desenvolvimento, sem essa variavel, continua usando a pasta do executavel.

O banco nao e copiado novamente nas execucoes seguintes, entao novos cadastros, edicoes, fotos e doacoes permanecem salvos. Cada perfil do Windows tem sua propria base local. A pasta de dados nao e sincronizada com outros computadores. Veja `DISTRIBUICAO_EXECUTAVEL_UNICO.md` para detalhes e recuperacao.

## Créditos e nota de segurança

Projeto acadêmico em grupo, feito por Beatriz junto com Bruno e Eduardo.

As credenciais de demonstração e o banco de dados existem no projeto original, mas foram deixados de fora deste repositório público por motivos de segurança.
