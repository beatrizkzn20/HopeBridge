#ifndef DB_H
#define DB_H

#include <stddef.h>
#include "indicadores.h"

/* Camada de acesso ao SQLite. Não depende do GTK. */

typedef struct {
    char nome[121];
    char tipo[40];        /* "Pessoa Física (CPF)" ou "Pessoa Jurídica (CNPJ)" */
    char documento[24];   /* só dígitos */
    char email[121];
    char telefone[24];    /* só dígitos */
} DoadorInfo;

typedef struct {
    char data[32];
    char entidade[161];   /* doador (ONG) ou ONG destinatária (histórico do doador) */
    char tipo_doador[40];
    double valor;
    int pix;
    int anonima;
} DoacaoRegistro;

typedef struct {
    int quantidade;
    double total;
    int anonimas;
    int identificadas;
    int pix;
    int cartao;
    double total_anonimas;
    double total_identificadas;
    double total_pix;
    double total_cartao;
} IndicadoresOng;

typedef struct {
    char periodo[16];
    int quantidade;
    double total;
} DoacaoResumoMes;

typedef struct {
    int  id;
    char razao[121];
    char cnpj[24];        /* só dígitos */
    char categoria[81];
    char email[121];
    char telefone[24];    /* só dígitos */
    char cep[12];
    char endereco[161];
    char descricao[6001];
    char pix[81];
    char banco[81];
    char agencia[12];
    char conta[24];
} OngInfo;

#define MAX_ONGS_LISTA 100
#define MAX_FOTOS      10
#define TAM_CAMINHO    300

/* ---- inicialização ---- */
const char *db_pasta_app(void);                 /* pasta onde ficam sistema.db, fotos/ e relatorios/ */
int  inicializar_banco(void);                   /* 1 = ok. Abre/cria/migra o banco */
int  db_abrir_arquivo(const char *caminho);     /* usado nos testes */
void fechar_banco(void);
const char *db_ultimo_erro(void);

/* ---- transações ---- */
int  db_iniciar_transacao(void);
int  db_confirmar(void);
void db_desfazer(void);

/* ---- contas ---- */
int  db_inserir_doador(const DoadorInfo *d, const char *senha, char *erro, size_t terro);  /* id (>0) ou 0 */
int  db_inserir_ong(const OngInfo *o, const char *senha, char *erro, size_t terro);        /* id (>0) ou 0 */
int  db_autenticar(int is_ong, const char *entrada, const char *senha, int *id, char *nome, size_t tam_nome);
int  db_nome_usuario(int is_ong, int id, char *nome, size_t tam);
int  db_buscar_doador(int id, DoadorInfo *saida);
int  db_buscar_ong(int id, OngInfo *saida);
int  db_listar_ongs(const char *filtro, OngInfo *saida, int max);

/* ---- fotos ---- */
int  db_inserir_foto(int ong_id, const char *caminho_relativo);
int  db_listar_fotos(int ong_id, char caminhos[][TAM_CAMINHO], int max);

/* ---- doações ---- */
int  db_inserir_doacao(int ong_id, int doador_id, double valor, int pix, int anonima, char *erro, size_t terro);
int  db_resumo_ong(int ong_id, int *quantidade, double *total);
void db_texto_doacoes_ong(int ong_id, char *buf, size_t tam);
void db_texto_doacoes_doador(int doador_id, char *buf, size_t tam);
int  db_inserir_doacao_detalhada(int ong_id, int doador_id, double valor, int pix,
                                const char *tipo_doador, char *erro, size_t terro);
int  db_resumo_doador(int doador_id, int *quantidade, double *total);
void db_texto_indicadores_ong(int ong_id, char *buf, size_t tam);
int db_listar_doacoes_ong(int ong_id, DoacaoRegistro *saida, int max);
int db_listar_doacoes_doador(int doador_id, DoacaoRegistro *saida, int max);
int db_indicadores_ong(int ong_id, IndicadoresOng *saida);
int db_evolucao_mensal_ong(int ong_id, DoacaoResumoMes *saida, int max);
int  db_atualizar_ong(int ong_id, const OngInfo *o, char *erro, size_t terro);
int  db_atualizar_doador_perfil(int doador_id, const char *nome, const char *email,
                                char *erro, size_t terro);
int  db_alterar_senha(int is_ong, int usuario_id, const char *senha_atual,
                      const char *senha_nova, char *erro, size_t terro);
int  db_apagar_fotos_ong(int ong_id);

/* ---- registro de sessão para o fluxo de autenticação ---- */
int  db_salvar_sessao(int is_ong, int usuario_id);
int  db_carregar_sessao(int *is_ong, int *usuario_id);
void db_encerrar_sessao(void);

#endif
