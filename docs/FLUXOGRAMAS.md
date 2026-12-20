# Fluxogramas — Plataforma de Doações para ONGs

## 1. Inicialização

```mermaid
flowchart TD
    A[Início] --> B[Inicializar GTK e tema visual]
    B --> C[Abrir ou criar sistema.db]
    C --> D{Banco disponível?}
    D -- Não --> E[Exibir erro e encerrar]
    D -- Sim --> F[Exibir tela inicial pública]
    F --> G[Login]
    F --> H[Registro]
```

## 2. Login

```mermaid
flowchart TD
    A[Tela inicial] --> B[Clicar em Entrar]
    B --> C[Informar e-mail e senha]
    C --> D{Credenciais válidas?}
    D -- Não --> E[Exibir erro e permitir nova tentativa]
    E --> C
    D -- Sim --> F[Identificar o tipo salvo da conta]
    F --> G{Perfil da conta}
    G -- ONG --> H[Menu exclusivo da ONG]
    G -- Doador --> I[Menu exclusivo do doador]
```

## 3. Registro

```mermaid
flowchart TD
    A[Tela inicial] --> B[Clicar em Cadastrar-se]
    B --> C[Escolher tipo de registro]
    C --> D[Cadastro de ONG]
    C --> E[Cadastro de doador]
    D --> F[Preencher acesso e dados institucionais]
    F --> G[Validar campos e 2 a 10 imagens]
    E --> H[Preencher os campos do cadastro de doador]
    H --> I[Validar os campos]
    G --> J{Dados válidos e e-mail disponível?}
    I --> J
    J -- Não --> K[Exibir erros e permitir correção]
    K --> F
    K --> H
    J -- Sim --> L[Salvar conta e perfil no SQLite]
    L --> M{Gravação concluída?}
    M -- Não --> N[Exibir falha sem confirmar sucesso]
    M -- Sim --> O[Exibir confirmação e abrir login]
```

## 4. Menu da ONG

```mermaid
flowchart TD
    A[Login como ONG] --> B[Painel inicial]
    B --> C[Dados da ONG]
    B --> D[Editar cadastro]
    B --> E[Doações recebidas]
    B --> F[Relatórios e indicadores]
    C --> G[Consultar dados institucionais em cartões e fotos]
    D --> H[Validar e salvar as próprias informações]
    E --> I[Listar somente doações destinadas à ONG]
    F --> J[Calcular indicadores da própria ONG]
    B --> K[Sair da conta]
    K --> L[Encerrar sessão e voltar à tela pública]
```

## 5. Menu do doador

```mermaid
flowchart TD
    A[Login como doador] --> B[Painel inicial]
    B --> C[Explorar ONGs]
    B --> D[Realizar doação]
    B --> E[Meu histórico]
    B --> F[Meu perfil]
    C --> G[Buscar e consultar detalhes públicos]
    D --> H[Selecionar ONG e preencher contribuição]
    E --> I[Consultar somente o próprio histórico]
    F --> J[Editar nome/e-mail ou alterar senha]
    B --> K[Sair da conta]
    K --> L[Encerrar sessão e voltar à tela pública]
```

## 6. Registro de doação

```mermaid
flowchart TD
    A[Realizar doação] --> B[Carregar ONGs cadastradas]
    B --> C{Existe alguma ONG?}
    C -- Não --> D[Informar que não há organizações cadastradas]
    C -- Sim --> E[Selecionar ONG destinatária]
    E --> F[Escolher pessoa física, pessoa jurídica ou anônimo]
    F --> G[Escolher Pix ou cartão]
    G --> H[Informar valor]
    H --> I{Valor maior que zero e dados válidos?}
    I -- Não --> J[Informar o erro e permitir correção]
    J --> E
    I -- Sim --> K[Confirmar intenção de registrar]
    K --> L[Gravar doação no SQLite]
    L --> M{Gravação ocorreu?}
    M -- Não --> N[Exibir falha sem confirmar registro]
    M -- Sim --> O[Atualizar painel, histórico e indicadores]
    O --> P[Exibir confirmação da contribuição]
```

## 7. Relatórios da ONG

```mermaid
flowchart TD
    A[Abrir relatórios] --> B[Consultar doações da ONG autenticada]
    B --> C{Há doações?}
    C -- Não --> D[Exibir mensagem de ausência de dados]
    C -- Sim --> E[Calcular total e média por doação]
    E --> F[Calcular quantidade e percentual de anônimas]
    F --> G[Calcular quantidade e percentual via Pix]
    G --> H[Exibir indicadores somente daquela ONG]
```
