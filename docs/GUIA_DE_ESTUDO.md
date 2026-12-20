# Guia de estudo — Plataforma de Doações para ONGs

## Arquitetura

A aplicação usa C com GTK 3 para a interface e SQLite para persistência. As telas de negócio usam as funções declaradas em `src/db.h`; as instruções SQL ficam concentradas em `src/db.c`, facilitando a revisão e reduzindo duplicação de acesso ao banco.

## Separação dos perfis

O login solicita e-mail e senha. Após validar a credencial, o sistema obtém o identificador e o tipo da conta em que ela foi cadastrada e abre o painel correspondente. O menu da ONG não tem acesso às telas do doador, e o doador consulta apenas o próprio histórico.

## Registro de contribuições

Uma doação contém ONG destinatária, conta do doador, valor, tipo da contribuição, método informado e data de registro. Os métodos são Pix e cartão. A opção anônima oculta a identidade do doador na lista da ONG, mas mantém a associação privada necessária para que o doador veja sua contribuição no histórico.

## Interface visual e telas de consulta

A área da ONG apresenta os dados institucionais em cartões separados por seção. A lista de doações e o histórico do doador utilizam cartões com data, valor, tipo de contribuição e forma de pagamento, com estados vazios claros quando não há registros. A área pública de exploração apresenta os detalhes da ONG em cartões e não publica os dados bancários completos. O texto fixo de responsabilidade no uso de dados não aparece mais como botão na tela inicial.

## Indicadores

Os indicadores são obtidos por consultas agregadas do SQLite e apresentados em cartões e barras visuais. Total e média são calculados a partir das doações da ONG autenticada; contagens e percentuais de contribuições anônimas, Pix e cartão usam como denominador a quantidade de doações dessa mesma ONG. Quando não há registros, a tela apresenta zeros e uma mensagem em vez de dividir por zero. Consultas específicas retornam estruturas com os registros para evitar depender de texto pré-formatado na interface.

## Segurança e validação

As senhas são armazenadas como hashes, não em texto puro. Operações de inserção e atualização usam instruções SQLite parametrizadas. O valor da contribuição precisa ser maior que zero. Os campos de CPF e CNPJ seguem a regra acadêmica deste projeto: validação de formato, quantidade e caracteres numéricos, sem validar matematicamente os dígitos verificadores.

## Limite funcional

Os relatórios e históricos organizam as contribuições cadastradas e permanecem vinculados à ONG de destino e à conta do doador correspondente.
