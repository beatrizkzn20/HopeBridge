#include "db.h"
#include "seguranca.h"
#include "validacao.h"
#include <sqlite3.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

#ifdef _WIN32
#include <io.h>
#define acesso_arquivo(p) (_access((p), 0) == 0)
#else
#include <unistd.h>
#define acesso_arquivo(p) (access((p), F_OK) == 0)
#endif

#ifdef _WIN32
#include <windows.h>
#endif

#define SCHEMA_VERSAO 2

static sqlite3 *db = NULL;
static char g_erro[512] = "";
static char g_pasta[1024] = ".";

/* ============================================================
 *  Utilitários internos
 * ============================================================ */

static void copiar(char *dest, size_t tam, const char *orig) {
    if (!dest || tam == 0) return;
    snprintf(dest, tam, "%s", orig ? orig : "");
}

static void guardar_erro(const char *msg) { copiar(g_erro, sizeof(g_erro), msg); }
const char *db_ultimo_erro(void) { return g_erro; }

static int executar(const char *sql) {
    char *msg = NULL;
    if (sqlite3_exec(db, sql, NULL, NULL, &msg) != SQLITE_OK) {
        guardar_erro(msg ? msg : "erro desconhecido");
        fprintf(stderr, "[SQLite] %s\n  em: %s\n", g_erro, sql);
        sqlite3_free(msg);
        return 0;
    }
    return 1;
}

static void erro_amigavel(const char *msg, char *erro, size_t terro) {
    if (!erro || terro == 0) return;
    if (strstr(msg, "UNIQUE")) {
        if      (strstr(msg, ".email"))     copiar(erro, terro, "Já existe um cadastro com este e-mail.");
        else if (strstr(msg, ".cnpj"))      copiar(erro, terro, "Já existe uma ONG cadastrada com este CNPJ.");
        else if (strstr(msg, ".documento")) copiar(erro, terro, "Já existe um cadastro com este CPF/CNPJ.");
        else if (strstr(msg, ".telefone"))  copiar(erro, terro, "Já existe um cadastro com este telefone.");
        else                                copiar(erro, terro, "Já existe um cadastro com estes dados.");
    } else {
        snprintf(erro, terro, "Erro no banco de dados: %s", msg);
    }
}

static int existe_tabela(const char *nome) {
    sqlite3_stmt *st;
    int achou = 0;
    if (sqlite3_prepare_v2(db, "SELECT 1 FROM sqlite_master WHERE type='table' AND name=?1;", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, nome, -1, SQLITE_TRANSIENT);
        achou = (sqlite3_step(st) == SQLITE_ROW);
        sqlite3_finalize(st);
    }
    return achou;
}

static int versao_esquema(void) {
    sqlite3_stmt *st;
    int v = 0;
    if (sqlite3_prepare_v2(db, "PRAGMA user_version;", -1, &st, NULL) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) v = sqlite3_column_int(st, 0);
        sqlite3_finalize(st);
    }
    return v;
}

/* Arquiva sem apagar um backup anterior. No POSIX, link() falha atomicamente
 * se o destino já existir; no Windows, rename() também não substitui destino. */
static int arquivar_banco_antigo(const char *caminho, char *backup, size_t tam_backup) {
    for (int i = 0; i < 1000; ++i) {
        if (i == 0) snprintf(backup, tam_backup, "%s.antigo.bak", caminho);
        else snprintf(backup, tam_backup, "%s.antigo.%d.bak", caminho, i);
        if (acesso_arquivo(backup)) continue;
#ifdef _WIN32
        if (rename(caminho, backup) == 0) return 1;
        /* Se outra execução criou esse nome entre a checagem e o rename,
         * tenta o próximo. Outros erros são reportados ao usuário. */
        if (acesso_arquivo(backup)) continue;
        return 0;
#else
        if (link(caminho, backup) == 0) {
            if (unlink(caminho) == 0) return 1;
            int erro_unlink = errno;
            (void)unlink(backup);
            errno = erro_unlink;
            return 0;
        }
        if (errno == EEXIST || acesso_arquivo(backup)) continue;
        return 0;
#endif
    }
    errno = EEXIST;
    return 0;
}

/* ============================================================
 *  Pasta do aplicativo e abertura do banco
 * ============================================================ */

const char *db_pasta_app(void) {
    static int pronto = 0;
    if (!pronto) {
        pronto = 1;
#ifdef _WIN32
        /* O empacotador de arquivo unico define HOPEBRIDGE_DATA_DIR para
           separar dados mutaveis (SQLite/fotos) do runtime extraido. Quando
           a variavel nao existe, preservamos o comportamento de desenvolvimento:
           os dados ficam ao lado do executavel. */
        {
            static wchar_t pasta_dados_w[32768];
            DWORD n_dados = GetEnvironmentVariableW(L"HOPEBRIDGE_DATA_DIR",
                                                    pasta_dados_w,
                                                    (DWORD)(sizeof(pasta_dados_w) / sizeof(pasta_dados_w[0])));
            if (n_dados > 0 && n_dados < (DWORD)(sizeof(pasta_dados_w) / sizeof(pasta_dados_w[0]))) {
                char pasta_utf8[1024];
                if (WideCharToMultiByte(CP_UTF8, 0, pasta_dados_w, -1,
                                        pasta_utf8, (int)sizeof(pasta_utf8), NULL, NULL) > 0 &&
                    pasta_utf8[0] != '\0') {
                    /* O launcher cria os diretorios-pai; aqui garantimos a pasta de dados. */
                    if (CreateDirectoryW(pasta_dados_w, NULL) || GetLastError() == ERROR_ALREADY_EXISTS) {
                        copiar(g_pasta, sizeof(g_pasta), pasta_utf8);
                        return g_pasta;
                    }
                }
            }
        }
        {
            wchar_t w[MAX_PATH];
            DWORD n = GetModuleFileNameW(NULL, w, MAX_PATH);
            if (n > 0 && n < MAX_PATH) {
                char u[1024];
                if (WideCharToMultiByte(CP_UTF8, 0, w, -1, u, (int)sizeof(u), NULL, NULL) > 0) {
                    char *barra = strrchr(u, '\\');
                    if (barra) { *barra = '\0'; copiar(g_pasta, sizeof(g_pasta), u); }
                }
            }
        }
#endif
    }
    return g_pasta;
}

static int criar_tabelas(void) {
    const char *sql =
        "CREATE TABLE IF NOT EXISTS doadores ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nome TEXT NOT NULL, tipo TEXT NOT NULL,"
        " documento TEXT NOT NULL UNIQUE,"
        " email TEXT NOT NULL UNIQUE COLLATE NOCASE,"
        " telefone TEXT NOT NULL UNIQUE,"
        " senha_hash TEXT NOT NULL);"

        "CREATE TABLE IF NOT EXISTS ongs ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " razao_social TEXT NOT NULL,"
        " cnpj TEXT NOT NULL UNIQUE,"
        " categoria TEXT NOT NULL,"
        " email TEXT NOT NULL UNIQUE COLLATE NOCASE,"
        " telefone TEXT NOT NULL UNIQUE,"
        " cep TEXT NOT NULL, endereco TEXT NOT NULL, descricao TEXT NOT NULL,"
        " pix TEXT NOT NULL, banco TEXT NOT NULL, agencia TEXT NOT NULL, conta TEXT NOT NULL,"
        " senha_hash TEXT NOT NULL);"

        "CREATE TABLE IF NOT EXISTS ong_fotos ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " ong_id INTEGER NOT NULL REFERENCES ongs(id) ON DELETE CASCADE,"
        " caminho TEXT NOT NULL);"

        "CREATE TABLE IF NOT EXISTS doacoes ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " ong_id INTEGER NOT NULL REFERENCES ongs(id) ON DELETE CASCADE,"
        " doador_id INTEGER NOT NULL REFERENCES doadores(id) ON DELETE CASCADE,"
        " valor REAL NOT NULL CHECK (valor > 0),"
        " forma TEXT NOT NULL CHECK (forma IN ('pix','cartao')),"
        " anonima INTEGER NOT NULL CHECK (anonima IN (0,1)),"
        " tipo_doador TEXT NOT NULL DEFAULT 'Pessoa Física',"
        " data TEXT NOT NULL DEFAULT (datetime('now','localtime')));"

        "CREATE TABLE IF NOT EXISTS sessao ("
        " id INTEGER PRIMARY KEY CHECK (id = 1),"
        " tipo TEXT NOT NULL, usuario_id INTEGER NOT NULL);";
    return executar(sql);
}

static int tabela_tem_coluna(const char *tabela, const char *coluna) {
    char sql[180];
    sqlite3_stmt *st = NULL;
    snprintf(sql, sizeof(sql), "PRAGMA table_info(%s);", tabela);
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;
    int encontrada = 0;
    while (sqlite3_step(st) == SQLITE_ROW) {
        const char *nome = (const char *)sqlite3_column_text(st, 1);
        if (nome && strcmp(nome, coluna) == 0) { encontrada = 1; break; }
    }
    sqlite3_finalize(st);
    return encontrada;
}

static int atualizar_esquema_doacoes(void) {
    /* Migração aditiva: preserva contas e doações já registradas. */
    if (existe_tabela("doacoes") && !tabela_tem_coluna("doacoes", "tipo_doador")) {
        return executar("ALTER TABLE doacoes ADD COLUMN tipo_doador TEXT NOT NULL DEFAULT 'Pessoa Física';");
    }
    return 1;
}

int db_abrir_arquivo(const char *caminho) {
    if (db) { sqlite3_close(db); db = NULL; }
    if (sqlite3_open(caminho, &db) != SQLITE_OK) {
        guardar_erro(db ? sqlite3_errmsg(db) : "sem memória");
        if (db) { sqlite3_close(db); db = NULL; }
        return 0;
    }
    sqlite3_busy_timeout(db, 3000);
    if (!executar("PRAGMA foreign_keys = ON;")) return 0;

    /* Banco antigo (versão 1: senhas em texto puro, sessão por nome): guarda cópia e recomeça limpo */
    if (versao_esquema() < SCHEMA_VERSAO && existe_tabela("doadores")) {
        sqlite3_close(db);
        db = NULL;
        char backup[1200];
        if (!arquivar_banco_antigo(caminho, backup, sizeof(backup))) {
            guardar_erro("Não foi possível arquivar o banco antigo sem sobrescrever um backup existente. Verifique as permissões e o espaço em disco.");
            return 0;
        }
        fprintf(stderr, "[SQLite] Banco antigo arquivado em %s (formato novo criado).\n", backup);
        if (sqlite3_open(caminho, &db) != SQLITE_OK) {
            guardar_erro(db ? sqlite3_errmsg(db) : "sem memória");
            if (db) { sqlite3_close(db); db = NULL; }
            return 0;
        }
        sqlite3_busy_timeout(db, 3000);
        if (!executar("PRAGMA foreign_keys = ON;")) return 0;
    }

    if (!criar_tabelas()) return 0;
    if (!atualizar_esquema_doacoes()) return 0;
    char pragma[64];
    snprintf(pragma, sizeof(pragma), "PRAGMA user_version = %d;", SCHEMA_VERSAO);
    return executar(pragma);
}

int inicializar_banco(void) {
    fprintf(stderr, "[diag] pasta do programa: %s\n", db_pasta_app());
    char caminho[1100];
    snprintf(caminho, sizeof(caminho), "%s/sistema.db", db_pasta_app());
    if (!db_abrir_arquivo(caminho)) {
        fprintf(stderr, "Erro ao abrir o banco '%s': %s\n", caminho, g_erro);
        return 0;
    }
    printf("Banco de dados: %s\n", caminho);
    return 1;
}

void fechar_banco(void) {
    if (db) { sqlite3_close(db); db = NULL; }
}

int db_iniciar_transacao(void) { return executar("BEGIN;"); }
int db_confirmar(void)         { return executar("COMMIT;"); }
void db_desfazer(void)         { sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL); }

/* ============================================================
 *  Contas
 * ============================================================ */

static int email_existe_em_perfil_oposto(int is_ong, const char *email) {
    if (!db || !email || !*email) return 0;
    const char *sql = is_ong
        ? "SELECT 1 FROM doadores WHERE email=?1 COLLATE NOCASE LIMIT 1;"
        : "SELECT 1 FROM ongs WHERE email=?1 COLLATE NOCASE LIMIT 1;";
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_text(st, 1, email, -1, SQLITE_TRANSIENT);
    int existe = sqlite3_step(st) == SQLITE_ROW;
    sqlite3_finalize(st);
    return existe;
}

int db_inserir_doador(const DoadorInfo *d, const char *senha, char *erro, size_t terro) {
    if (!db) { copiar(erro, terro, "Banco de dados não está aberto."); return 0; }
    if (email_existe_em_perfil_oposto(0, d->email)) { copiar(erro, terro, "Este e-mail já está associado a outra conta da plataforma."); return 0; }
    char hash[128];
    if (!hash_senha(senha, hash, sizeof(hash))) {
        copiar(erro, terro, "Não foi possível gerar o hash seguro da senha. Tente novamente.");
        return 0;
    }

    sqlite3_stmt *st;
    const char *sql = "INSERT INTO doadores (nome, tipo, documento, email, telefone, senha_hash) VALUES (?1,?2,?3,?4,?5,?6);";
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) { erro_amigavel(sqlite3_errmsg(db), erro, terro); return 0; }
    sqlite3_bind_text(st, 1, d->nome, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, d->tipo, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, d->documento, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, d->email, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 5, d->telefone, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 6, hash, -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) { erro_amigavel(sqlite3_errmsg(db), erro, terro); return 0; }
    return (int)sqlite3_last_insert_rowid(db);
}

int db_inserir_ong(const OngInfo *o, const char *senha, char *erro, size_t terro) {
    if (!db) { copiar(erro, terro, "Banco de dados não está aberto."); return 0; }
    if (email_existe_em_perfil_oposto(1, o->email)) { copiar(erro, terro, "Este e-mail já está associado a outra conta da plataforma."); return 0; }
    char hash[128];
    if (!hash_senha(senha, hash, sizeof(hash))) {
        copiar(erro, terro, "Não foi possível gerar o hash seguro da senha. Tente novamente.");
        return 0;
    }

    sqlite3_stmt *st;
    const char *sql = "INSERT INTO ongs (razao_social, cnpj, categoria, email, telefone, cep, endereco, descricao,"
                      " pix, banco, agencia, conta, senha_hash) VALUES (?1,?2,?3,?4,?5,?6,?7,?8,?9,?10,?11,?12,?13);";
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) { erro_amigavel(sqlite3_errmsg(db), erro, terro); return 0; }
    const char *v[12] = { o->razao, o->cnpj, o->categoria, o->email, o->telefone, o->cep, o->endereco,
                          o->descricao, o->pix, o->banco, o->agencia, o->conta };
    for (int i = 0; i < 12; i++) sqlite3_bind_text(st, i + 1, v[i], -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 13, hash, -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) { erro_amigavel(sqlite3_errmsg(db), erro, terro); return 0; }
    return (int)sqlite3_last_insert_rowid(db);
}

int db_autenticar(int is_ong, const char *entrada, const char *senha, int *id, char *nome, size_t tam_nome) {
    if (!db || !entrada || !senha || entrada[0] == '\0' || senha[0] == '\0') return 0;

    /* e-mail é comparado como texto; CPF/CNPJ/telefone só pelos dígitos */
    char chave[160];
    if (strchr(entrada, '@')) copiar(chave, sizeof(chave), entrada);
    else remover_formatacao_numerica(entrada, chave, sizeof(chave));
    if (chave[0] == '\0') return 0;

    const char *sql = is_ong
        ? "SELECT id, razao_social, senha_hash FROM ongs WHERE email = ?1 OR cnpj = ?1 OR telefone = ?1;"
        : "SELECT id, nome, senha_hash FROM doadores WHERE email = ?1 OR documento = ?1 OR telefone = ?1;";
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_text(st, 1, chave, -1, SQLITE_TRANSIENT);

    int ok = 0, usuario_id = 0;
    char hash_antigo[256] = "";
    while (sqlite3_step(st) == SQLITE_ROW) {
        const char *hash = (const char *)sqlite3_column_text(st, 2);
        if (verificar_senha(senha, hash)) {
            ok = 1;
            usuario_id = sqlite3_column_int(st, 0);
            copiar(hash_antigo, sizeof(hash_antigo), hash);
            if (id) *id = usuario_id;
            if (nome) copiar(nome, tam_nome, (const char *)sqlite3_column_text(st, 1));
            break;
        }
    }
    sqlite3_finalize(st);

    /* Atualização gradual dos hashes antigos no primeiro login bem-sucedido.
     * Se o upgrade falhar, a autenticação atual ainda é válida e o hash antigo
     * permanece para nova tentativa futura. */
    if (ok && hash_senha_precisa_atualizacao(hash_antigo)) {
        char hash_novo[128];
        if (hash_senha(senha, hash_novo, sizeof(hash_novo))) {
            const char *upd = is_ong
                ? "UPDATE ongs SET senha_hash = ?1 WHERE id = ?2 AND senha_hash = ?3;"
                : "UPDATE doadores SET senha_hash = ?1 WHERE id = ?2 AND senha_hash = ?3;";
            sqlite3_stmt *up = NULL;
            if (sqlite3_prepare_v2(db, upd, -1, &up, NULL) == SQLITE_OK) {
                sqlite3_bind_text(up, 1, hash_novo, -1, SQLITE_TRANSIENT);
                sqlite3_bind_int(up, 2, usuario_id);
                sqlite3_bind_text(up, 3, hash_antigo, -1, SQLITE_TRANSIENT);
                (void)sqlite3_step(up);
                sqlite3_finalize(up);
            }
        }
    }
    return ok;
}

int db_buscar_doador(int id, DoadorInfo *saida) {
    if (!db || !saida || id <= 0) return 0;
    sqlite3_stmt *st = NULL;
    const char *sql = "SELECT nome,tipo,documento,email,telefone FROM doadores WHERE id=?1;";
    if (sqlite3_prepare_v2(db,sql,-1,&st,NULL)!=SQLITE_OK) return 0;
    sqlite3_bind_int(st,1,id);
    int ok=0;
    if (sqlite3_step(st)==SQLITE_ROW) {
        memset(saida,0,sizeof(*saida));
        snprintf(saida->nome,sizeof(saida->nome),"%s",sqlite3_column_text(st,0));
        snprintf(saida->tipo,sizeof(saida->tipo),"%s",sqlite3_column_text(st,1));
        snprintf(saida->documento,sizeof(saida->documento),"%s",sqlite3_column_text(st,2));
        snprintf(saida->email,sizeof(saida->email),"%s",sqlite3_column_text(st,3));
        snprintf(saida->telefone,sizeof(saida->telefone),"%s",sqlite3_column_text(st,4));
        ok=1;
    }
    sqlite3_finalize(st);
    return ok;
}

int db_nome_usuario(int is_ong, int id, char *nome, size_t tam) {
    if (!db) return 0;
    sqlite3_stmt *st;
    const char *sql = is_ong ? "SELECT razao_social FROM ongs WHERE id = ?1;" : "SELECT nome FROM doadores WHERE id = ?1;";
    int ok = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, id);
        if (sqlite3_step(st) == SQLITE_ROW) { copiar(nome, tam, (const char *)sqlite3_column_text(st, 0)); ok = 1; }
        sqlite3_finalize(st);
    }
    return ok;
}

static void ler_ong(sqlite3_stmt *st, OngInfo *o) {
    o->id = sqlite3_column_int(st, 0);
    copiar(o->razao,     sizeof(o->razao),     (const char *)sqlite3_column_text(st, 1));
    copiar(o->cnpj,      sizeof(o->cnpj),      (const char *)sqlite3_column_text(st, 2));
    copiar(o->categoria, sizeof(o->categoria), (const char *)sqlite3_column_text(st, 3));
    copiar(o->email,     sizeof(o->email),     (const char *)sqlite3_column_text(st, 4));
    copiar(o->telefone,  sizeof(o->telefone),  (const char *)sqlite3_column_text(st, 5));
    copiar(o->cep,       sizeof(o->cep),       (const char *)sqlite3_column_text(st, 6));
    copiar(o->endereco,  sizeof(o->endereco),  (const char *)sqlite3_column_text(st, 7));
    copiar(o->descricao, sizeof(o->descricao), (const char *)sqlite3_column_text(st, 8));
    copiar(o->pix,       sizeof(o->pix),       (const char *)sqlite3_column_text(st, 9));
    copiar(o->banco,     sizeof(o->banco),     (const char *)sqlite3_column_text(st, 10));
    copiar(o->agencia,   sizeof(o->agencia),   (const char *)sqlite3_column_text(st, 11));
    copiar(o->conta,     sizeof(o->conta),     (const char *)sqlite3_column_text(st, 12));
}

#define COLUNAS_ONG "id, razao_social, cnpj, categoria, email, telefone, cep, endereco, descricao, pix, banco, agencia, conta"

int db_buscar_ong(int id, OngInfo *saida) {
    if (!db) return 0;
    sqlite3_stmt *st;
    int ok = 0;
    if (sqlite3_prepare_v2(db, "SELECT " COLUNAS_ONG " FROM ongs WHERE id = ?1;", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, id);
        if (sqlite3_step(st) == SQLITE_ROW) { ler_ong(st, saida); ok = 1; }
        sqlite3_finalize(st);
    }
    return ok;
}

int db_listar_ongs(const char *filtro, OngInfo *saida, int max) {
    if (!db) return 0;
    char padrao[200];
    snprintf(padrao, sizeof(padrao), "%%%s%%", filtro ? filtro : "");
    sqlite3_stmt *st;
    int n = 0;
    const char *sql = "SELECT " COLUNAS_ONG " FROM ongs WHERE razao_social LIKE ?1 OR categoria LIKE ?1"
                      " ORDER BY razao_social COLLATE NOCASE LIMIT ?2;";
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, padrao, -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(st, 2, max);
        while (n < max && sqlite3_step(st) == SQLITE_ROW) ler_ong(st, &saida[n++]);
        sqlite3_finalize(st);
    }
    return n;
}

/* ============================================================
 *  Fotos
 * ============================================================ */

int db_inserir_foto(int ong_id, const char *caminho) {
    if (!db) return 0;
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(db, "INSERT INTO ong_fotos (ong_id, caminho) VALUES (?1, ?2);", -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_int(st, 1, ong_id);
    sqlite3_bind_text(st, 2, caminho, -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    return rc == SQLITE_DONE;
}

int db_listar_fotos(int ong_id, char caminhos[][TAM_CAMINHO], int max) {
    if (!db) return 0;
    sqlite3_stmt *st;
    int n = 0;
    if (sqlite3_prepare_v2(db, "SELECT caminho FROM ong_fotos WHERE ong_id = ?1 ORDER BY id;", -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, ong_id);
        while (n < max && sqlite3_step(st) == SQLITE_ROW) copiar(caminhos[n++], TAM_CAMINHO, (const char *)sqlite3_column_text(st, 0));
        sqlite3_finalize(st);
    }
    return n;
}

/* ============================================================
 *  Doações
 * ============================================================ */

int db_inserir_doacao_detalhada(int ong_id, int doador_id, double valor, int pix,
                                const char *tipo_doador, char *erro, size_t terro) {
    if (!db) { copiar(erro, terro, "Banco de dados não está aberto."); return 0; }
    if (!validar_valor_doacao(valor, erro, terro)) return 0;
    const char *tipo = tipo_doador ? tipo_doador : "Pessoa Física";
    int anonima = (strcmp(tipo, "Anônimo") == 0 || strcmp(tipo, "Anonimo") == 0);
    if (strcmp(tipo, "Pessoa Física") != 0 && strcmp(tipo, "Pessoa Jurídica") != 0 && !anonima) {
        copiar(erro, terro, "Selecione Pessoa Física, Pessoa Jurídica ou Anônimo.");
        return 0;
    }
    sqlite3_stmt *st;
    const char *sql = "INSERT INTO doacoes (ong_id, doador_id, valor, forma, anonima, tipo_doador) VALUES (?1,?2,?3,?4,?5,?6);";
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) { erro_amigavel(sqlite3_errmsg(db), erro, terro); return 0; }
    sqlite3_bind_int(st, 1, ong_id);
    sqlite3_bind_int(st, 2, doador_id);
    sqlite3_bind_double(st, 3, valor);
    sqlite3_bind_text(st, 4, pix ? "pix" : "cartao", -1, SQLITE_STATIC);
    sqlite3_bind_int(st, 5, anonima ? 1 : 0);
    sqlite3_bind_text(st, 6, tipo, -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    if (rc != SQLITE_DONE) { erro_amigavel(sqlite3_errmsg(db), erro, terro); return 0; }
    return (int)sqlite3_last_insert_rowid(db);
}

int db_inserir_doacao(int ong_id, int doador_id, double valor, int pix, int anonima, char *erro, size_t terro) {
    if (!db) { copiar(erro, terro, "Banco de dados não está aberto."); return 0; }
    if (!validar_valor_doacao(valor, erro, terro)) return 0;
    sqlite3_stmt *st = NULL;
    const char *sql = "INSERT INTO doacoes (ong_id,doador_id,valor,forma,anonima,tipo_doador) VALUES (?1,?2,?3,?4,?5,?6);";
    if (sqlite3_prepare_v2(db,sql,-1,&st,NULL)!=SQLITE_OK) { erro_amigavel(sqlite3_errmsg(db),erro,terro); return 0; }
    sqlite3_bind_int(st,1,ong_id); sqlite3_bind_int(st,2,doador_id); sqlite3_bind_double(st,3,valor);
    sqlite3_bind_text(st,4,pix ? "pix" : "cartao",-1,SQLITE_STATIC);
    sqlite3_bind_int(st,5,anonima ? 1 : 0);
    sqlite3_bind_text(st,6,anonima ? "Anônimo" : "Pessoa Física",-1,SQLITE_STATIC);
    int rc=sqlite3_step(st); sqlite3_finalize(st);
    if (rc!=SQLITE_DONE) { erro_amigavel(sqlite3_errmsg(db),erro,terro); return 0; }
    return (int)sqlite3_last_insert_rowid(db);
}

int db_resumo_ong(int ong_id, int *quantidade, double *total) {
    *quantidade = 0; *total = 0;
    if (!db) return 0;
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(db, "SELECT COUNT(*), COALESCE(SUM(valor),0) FROM doacoes WHERE ong_id = ?1;", -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_int(st, 1, ong_id);
    if (sqlite3_step(st) == SQLITE_ROW) { *quantidade = sqlite3_column_int(st, 0); *total = sqlite3_column_double(st, 1); }
    sqlite3_finalize(st);
    return 1;
}

static void anexar_linha(char *buf, size_t tam, const char *fmt, const char *a, const char *b, double valor, const char *forma) {
    char moeda[64];
    formatar_moeda(valor, moeda, sizeof(moeda));
    size_t len = strlen(buf);
    if (len + 1 < tam) snprintf(buf + len, tam - len, fmt, a ? a : "", b ? b : "", moeda, forma ? forma : "");
}

void db_texto_doacoes_ong(int ong_id, char *buf, size_t tam) {
    if (!buf || tam == 0) return;
    buf[0] = '\0';
    if (!db) return;
    sqlite3_stmt *st;
    const char *sql = "SELECT strftime('%d/%m/%Y %H:%M', d.data), "
                      "CASE WHEN d.anonima=1 OR d.tipo_doador='Anônimo' THEN 'Doador anônimo' "
                      "ELSE COALESCE(o.nome,'Doador') || ' (' || COALESCE(d.tipo_doador,'Pessoa Física') || ')' END, "
                      "d.valor, d.forma FROM doacoes d LEFT JOIN doadores o ON o.id=d.doador_id "
                      "WHERE d.ong_id=?1 ORDER BY d.data DESC, d.id DESC LIMIT 500;";
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return;
    sqlite3_bind_int(st, 1, ong_id);
    int n = 0;
    while (sqlite3_step(st) == SQLITE_ROW) {
        const char *forma = (const char *)sqlite3_column_text(st, 3);
        anexar_linha(buf, tam, "%s | %s | %s | %s\n",
                     (const char *)sqlite3_column_text(st, 0),
                     (const char *)sqlite3_column_text(st, 1), sqlite3_column_double(st, 2),
                     (forma && strcmp(forma, "pix") == 0) ? "Pix" : "Cartão");
        n++;
    }
    sqlite3_finalize(st);
    if (n == 0) copiar(buf, tam, "Nenhuma doação recebida ainda.\n");
}

void db_texto_doacoes_doador(int doador_id, char *buf, size_t tam) {
    if (!buf || tam == 0) return;
    buf[0] = '\0';
    if (!db) return;
    sqlite3_stmt *st;
    const char *sql = "SELECT strftime('%d/%m/%Y %H:%M', d.data), o.razao_social, d.valor, d.forma, "
                      "COALESCE(d.tipo_doador,'Pessoa Física') FROM doacoes d JOIN ongs o ON o.id=d.ong_id "
                      "WHERE d.doador_id=?1 ORDER BY d.data DESC, d.id DESC LIMIT 500;";
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return;
    sqlite3_bind_int(st, 1, doador_id);
    int n = 0;
    double total = 0;
    while (sqlite3_step(st) == SQLITE_ROW) {
        const char *forma = (const char *)sqlite3_column_text(st, 3);
        const char *tipo = (const char *)sqlite3_column_text(st, 4);
        double v = sqlite3_column_double(st, 2);
        total += v;
        char desc[250];
        snprintf(desc, sizeof(desc), "%s | %s", tipo ? tipo : "Pessoa Física", (forma && strcmp(forma, "pix") == 0) ? "Pix" : "Cartão");
        anexar_linha(buf, tam, "%s | %s | %s | %s\n",
                     (const char *)sqlite3_column_text(st, 0),
                     (const char *)sqlite3_column_text(st, 1), v, desc);
        n++;
    }
    sqlite3_finalize(st);
    if (n == 0) { copiar(buf, tam, "Você ainda não fez nenhuma doação. Explore as ONGs para conhecer projetos e contribuir.\n"); return; }
    char moeda[64];
    formatar_moeda(total, moeda, sizeof(moeda));
    size_t len = strlen(buf);
    if (len + 1 < tam) snprintf(buf + len, tam - len, "\nTotal doado: %s em %d %s.\n", moeda, n, n == 1 ? "doação" : "doações");
}

int db_resumo_doador(int doador_id, int *quantidade, double *total) {
    if (quantidade) *quantidade = 0;
    if (total) *total = 0;
    if (!db) return 0;
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(db, "SELECT COUNT(*), COALESCE(SUM(valor),0) FROM doacoes WHERE doador_id=?1;", -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_int(st, 1, doador_id);
    int ok = 0;
    if (sqlite3_step(st) == SQLITE_ROW) {
        if (quantidade) *quantidade = sqlite3_column_int(st, 0);
        if (total) *total = sqlite3_column_double(st, 1);
        ok = 1;
    }
    sqlite3_finalize(st);
    return ok;
}

int db_listar_doacoes_ong(int ong_id, DoacaoRegistro *saida, int max) {
    if (!db || !saida || max <= 0 || ong_id <= 0) return 0;
    sqlite3_stmt *st = NULL;
    const char *sql =
        "SELECT strftime('%d/%m/%Y %H:%M', d.data), "
        "CASE WHEN d.anonima=1 OR d.tipo_doador='Anônimo' THEN 'Doador anônimo' "
        "ELSE COALESCE(o.nome,'Doador') END, "
        "COALESCE(d.tipo_doador,'Pessoa Física'), d.valor, d.forma, "
        "CASE WHEN d.anonima=1 OR d.tipo_doador='Anônimo' THEN 1 ELSE 0 END "
        "FROM doacoes d LEFT JOIN doadores o ON o.id=d.doador_id "
        "WHERE d.ong_id=?1 ORDER BY d.data DESC, d.id DESC LIMIT ?2;";
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_int(st, 1, ong_id);
    sqlite3_bind_int(st, 2, max);
    int n = 0;
    while (n < max && sqlite3_step(st) == SQLITE_ROW) {
        const char *data = (const char *)sqlite3_column_text(st, 0);
        const char *nome = (const char *)sqlite3_column_text(st, 1);
        const char *tipo = (const char *)sqlite3_column_text(st, 2);
        const char *forma = (const char *)sqlite3_column_text(st, 4);
        snprintf(saida[n].data, sizeof(saida[n].data), "%s", data ? data : "Data indisponível");
        snprintf(saida[n].entidade, sizeof(saida[n].entidade), "%s", nome ? nome : "Doador");
        snprintf(saida[n].tipo_doador, sizeof(saida[n].tipo_doador), "%s", tipo ? tipo : "Pessoa Física");
        saida[n].valor = sqlite3_column_double(st, 3);
        saida[n].pix = forma && strcmp(forma, "pix") == 0;
        saida[n].anonima = sqlite3_column_int(st, 5) != 0;
        n++;
    }
    sqlite3_finalize(st);
    return n;
}

int db_listar_doacoes_doador(int doador_id, DoacaoRegistro *saida, int max) {
    if (!db || !saida || max <= 0 || doador_id <= 0) return 0;
    sqlite3_stmt *st = NULL;
    const char *sql =
        "SELECT strftime('%d/%m/%Y %H:%M', d.data), o.razao_social, "
        "COALESCE(d.tipo_doador,'Pessoa Física'), d.valor, d.forma, "
        "CASE WHEN d.anonima=1 OR d.tipo_doador='Anônimo' THEN 1 ELSE 0 END "
        "FROM doacoes d JOIN ongs o ON o.id=d.ong_id "
        "WHERE d.doador_id=?1 ORDER BY d.data DESC, d.id DESC LIMIT ?2;";
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_int(st, 1, doador_id);
    sqlite3_bind_int(st, 2, max);
    int n = 0;
    while (n < max && sqlite3_step(st) == SQLITE_ROW) {
        const char *data = (const char *)sqlite3_column_text(st, 0);
        const char *ong = (const char *)sqlite3_column_text(st, 1);
        const char *tipo = (const char *)sqlite3_column_text(st, 2);
        const char *forma = (const char *)sqlite3_column_text(st, 4);
        snprintf(saida[n].data, sizeof(saida[n].data), "%s", data ? data : "Data indisponível");
        snprintf(saida[n].entidade, sizeof(saida[n].entidade), "%s", ong ? ong : "ONG");
        snprintf(saida[n].tipo_doador, sizeof(saida[n].tipo_doador), "%s", tipo ? tipo : "Pessoa Física");
        saida[n].valor = sqlite3_column_double(st, 3);
        saida[n].pix = forma && strcmp(forma, "pix") == 0;
        saida[n].anonima = sqlite3_column_int(st, 5) != 0;
        n++;
    }
    sqlite3_finalize(st);
    return n;
}

int db_indicadores_ong(int ong_id, IndicadoresOng *saida) {
    if (!db || !saida || ong_id <= 0) return 0;
    memset(saida, 0, sizeof(*saida));
    sqlite3_stmt *st = NULL;
    const char *sql =
        "SELECT COUNT(*), COALESCE(SUM(valor),0), "
        "COALESCE(SUM(CASE WHEN anonima=1 OR tipo_doador='Anônimo' THEN 1 ELSE 0 END),0), "
        "COALESCE(SUM(CASE WHEN anonima=0 AND tipo_doador<>'Anônimo' THEN 1 ELSE 0 END),0), "
        "COALESCE(SUM(CASE WHEN forma='pix' THEN 1 ELSE 0 END),0), "
        "COALESCE(SUM(CASE WHEN forma='cartao' THEN 1 ELSE 0 END),0), "
        "COALESCE(SUM(CASE WHEN anonima=1 OR tipo_doador='Anônimo' THEN valor ELSE 0 END),0), "
        "COALESCE(SUM(CASE WHEN anonima=0 AND tipo_doador<>'Anônimo' THEN valor ELSE 0 END),0), "
        "COALESCE(SUM(CASE WHEN forma='pix' THEN valor ELSE 0 END),0), "
        "COALESCE(SUM(CASE WHEN forma='cartao' THEN valor ELSE 0 END),0) "
        "FROM doacoes WHERE ong_id=?1;";
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_int(st, 1, ong_id);
    int ok = 0;
    if (sqlite3_step(st) == SQLITE_ROW) {
        saida->quantidade = sqlite3_column_int(st, 0);
        saida->total = sqlite3_column_double(st, 1);
        saida->anonimas = sqlite3_column_int(st, 2);
        saida->identificadas = sqlite3_column_int(st, 3);
        saida->pix = sqlite3_column_int(st, 4);
        saida->cartao = sqlite3_column_int(st, 5);
        saida->total_anonimas = sqlite3_column_double(st, 6);
        saida->total_identificadas = sqlite3_column_double(st, 7);
        saida->total_pix = sqlite3_column_double(st, 8);
        saida->total_cartao = sqlite3_column_double(st, 9);
        ok = 1;
    }
    sqlite3_finalize(st);
    return ok;
}

int db_evolucao_mensal_ong(int ong_id, DoacaoResumoMes *saida, int max) {
    if (!db || !saida || max <= 0 || ong_id <= 0) return 0;
    sqlite3_stmt *st = NULL;
    const char *sql =
        "SELECT strftime('%m/%Y', data), COUNT(*), COALESCE(SUM(valor),0) "
        "FROM doacoes WHERE ong_id=?1 "
        "GROUP BY strftime('%Y-%m', data) "
        "ORDER BY strftime('%Y-%m', data) DESC LIMIT ?2;";
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_int(st, 1, ong_id);
    sqlite3_bind_int(st, 2, max);
    int n = 0;
    while (n < max && sqlite3_step(st) == SQLITE_ROW) {
        const char *periodo = (const char *)sqlite3_column_text(st, 0);
        snprintf(saida[n].periodo, sizeof(saida[n].periodo), "%s", periodo ? periodo : "Período");
        saida[n].quantidade = sqlite3_column_int(st, 1);
        saida[n].total = sqlite3_column_double(st, 2);
        n++;
    }
    sqlite3_finalize(st);
    return n;
}

void db_texto_indicadores_ong(int ong_id, char *buf, size_t tam) {
    if (!buf || tam == 0) return;
    buf[0] = '\0';
    if (!db) return;
    sqlite3_stmt *st;
    const char *sql = "SELECT COUNT(*), COALESCE(SUM(valor),0), "
                      "SUM(CASE WHEN anonima=1 OR tipo_doador='Anônimo' THEN 1 ELSE 0 END), "
                      "SUM(CASE WHEN forma='pix' THEN 1 ELSE 0 END) FROM doacoes WHERE ong_id=?1;";
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) { copiar(buf,tam,"Não foi possível calcular os indicadores.\n"); return; }
    sqlite3_bind_int(st, 1, ong_id);
    int n=0, anon=0, pix=0; double total=0;
    if (sqlite3_step(st) == SQLITE_ROW) {
        n=sqlite3_column_int(st,0); total=sqlite3_column_double(st,1);
        anon=sqlite3_column_int(st,2); pix=sqlite3_column_int(st,3);
    }
    sqlite3_finalize(st);
    char moeda[64], media[64];
    formatar_moeda(total, moeda, sizeof(moeda));
    formatar_moeda(n ? total / n : 0, media, sizeof(media));
    if (!n) {
        snprintf(buf, tam, "Ainda não há doações registradas para esta ONG.\n\nQuando as primeiras contribuições forem registradas, os indicadores aparecerão aqui.");
        return;
    }
    snprintf(buf, tam,
             "INDICADORES DA SUA ORGANIZAÇÃO\n\n"
             "Total arrecadado: %s\n"
             "Quantidade de doações: %d\n"
             "Média por doação: %s\n"
             "Doações anônimas: %d (%.1f%%)\n"
             "Doações via Pix: %d (%.1f%%)\n"
             "Doações via cartão: %d (%.1f%%)",
             moeda, n, media, anon, 100.0 * anon / n, pix, 100.0 * pix / n,
             n - pix, 100.0 * (n - pix) / n);
}

int db_atualizar_ong(int ong_id, const OngInfo *o, char *erro, size_t terro) {
    if (!db || !o || ong_id <= 0) { copiar(erro, terro, "Dados inválidos para atualizar a ONG."); return 0; }
    if (email_existe_em_perfil_oposto(1, o->email)) { copiar(erro, terro, "Este e-mail já está associado a outra conta da plataforma."); return 0; }
    sqlite3_stmt *st = NULL;
    const char *sql = "UPDATE ongs SET razao_social=?1, cnpj=?2, categoria=?3, email=?4, telefone=?5, cep=?6, endereco=?7, "
                      "descricao=?8, pix=?9, banco=?10, agencia=?11, conta=?12 WHERE id=?13;";
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK) { erro_amigavel(sqlite3_errmsg(db), erro, terro); return 0; }
    const char *v[12] = {o->razao,o->cnpj,o->categoria,o->email,o->telefone,o->cep,o->endereco,o->descricao,o->pix,o->banco,o->agencia,o->conta};
    for (int i=0; i<12; i++) sqlite3_bind_text(st,i+1,v[i] ? v[i] : "",-1,SQLITE_TRANSIENT);
    sqlite3_bind_int(st,13,ong_id);
    int rc=sqlite3_step(st); sqlite3_finalize(st);
    if (rc != SQLITE_DONE) { erro_amigavel(sqlite3_errmsg(db),erro,terro); return 0; }
    if (sqlite3_changes(db) == 0) { copiar(erro,terro,"Nenhuma informação foi alterada."); return 0; }
    return 1;
}

int db_atualizar_doador_perfil(int doador_id, const char *nome, const char *email, char *erro, size_t terro) {
    if (!db || !nome || !email || doador_id <= 0) { copiar(erro,terro,"Dados inválidos para atualizar o perfil."); return 0; }
    if (email_existe_em_perfil_oposto(0, email)) { copiar(erro,terro,"Este e-mail já está associado a outra conta da plataforma."); return 0; }
    sqlite3_stmt *st=NULL;
    if (sqlite3_prepare_v2(db,"UPDATE doadores SET nome=?1,email=?2 WHERE id=?3;",-1,&st,NULL)!=SQLITE_OK) { erro_amigavel(sqlite3_errmsg(db),erro,terro); return 0; }
    sqlite3_bind_text(st,1,nome,-1,SQLITE_TRANSIENT); sqlite3_bind_text(st,2,email,-1,SQLITE_TRANSIENT); sqlite3_bind_int(st,3,doador_id);
    int rc=sqlite3_step(st); sqlite3_finalize(st);
    if (rc!=SQLITE_DONE) { erro_amigavel(sqlite3_errmsg(db),erro,terro); return 0; }
    if (sqlite3_changes(db)==0) { copiar(erro,terro,"Não houve alterações no perfil."); return 0; }
    return 1;
}

int db_alterar_senha(int is_ong, int usuario_id, const char *senha_atual, const char *senha_nova, char *erro, size_t terro) {
    if (!db || usuario_id <= 0 || !senha_atual || !senha_nova || !*senha_atual || !*senha_nova) {
        copiar(erro,terro,"Preencha a senha atual e a nova senha."); return 0;
    }
    const char *sel = is_ong ? "SELECT senha_hash FROM ongs WHERE id=?1;" : "SELECT senha_hash FROM doadores WHERE id=?1;";
    sqlite3_stmt *st=NULL;
    if (sqlite3_prepare_v2(db,sel,-1,&st,NULL)!=SQLITE_OK) { copiar(erro,terro,sqlite3_errmsg(db)); return 0; }
    sqlite3_bind_int(st,1,usuario_id);
    char hash_atual[256]="";
    if (sqlite3_step(st)==SQLITE_ROW) snprintf(hash_atual,sizeof(hash_atual),"%s",sqlite3_column_text(st,0));
    sqlite3_finalize(st);
    if (!*hash_atual || !verificar_senha(senha_atual,hash_atual)) { copiar(erro,terro,"A senha atual não confere."); return 0; }
    char hash_novo[128];
    if (!hash_senha(senha_nova,hash_novo,sizeof(hash_novo))) { copiar(erro,terro,"Não foi possível proteger a nova senha."); return 0; }
    const char *upd = is_ong ? "UPDATE ongs SET senha_hash=?1 WHERE id=?2;" : "UPDATE doadores SET senha_hash=?1 WHERE id=?2;";
    if (sqlite3_prepare_v2(db,upd,-1,&st,NULL)!=SQLITE_OK) { copiar(erro,terro,sqlite3_errmsg(db)); return 0; }
    sqlite3_bind_text(st,1,hash_novo,-1,SQLITE_TRANSIENT); sqlite3_bind_int(st,2,usuario_id);
    int rc=sqlite3_step(st); sqlite3_finalize(st);
    if (rc!=SQLITE_DONE) { copiar(erro,terro,sqlite3_errmsg(db)); return 0; }
    return 1;
}

int db_apagar_fotos_ong(int ong_id) {
    if (!db || ong_id <= 0) return 0;
    sqlite3_stmt *st=NULL;
    if (sqlite3_prepare_v2(db,"DELETE FROM ong_fotos WHERE ong_id=?1;",-1,&st,NULL)!=SQLITE_OK) return 0;
    sqlite3_bind_int(st,1,ong_id);
    int rc=sqlite3_step(st); sqlite3_finalize(st);
    return rc==SQLITE_DONE;
}

/* ============================================================
 *  Sessão
 * ============================================================ */

int db_salvar_sessao(int is_ong, int usuario_id) {
    if (!db) return 0;
    sqlite3_stmt *st;
    if (sqlite3_prepare_v2(db, "INSERT OR REPLACE INTO sessao (id, tipo, usuario_id) VALUES (1, ?1, ?2);", -1, &st, NULL) != SQLITE_OK) return 0;
    sqlite3_bind_text(st, 1, is_ong ? "ong" : "doador", -1, SQLITE_STATIC);
    sqlite3_bind_int(st, 2, usuario_id);
    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    return rc == SQLITE_DONE;
}

int db_carregar_sessao(int *is_ong, int *usuario_id) {
    if (!db) return 0;
    sqlite3_stmt *st;
    int ok = 0;
    if (sqlite3_prepare_v2(db, "SELECT tipo, usuario_id FROM sessao WHERE id = 1;", -1, &st, NULL) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) {
            const char *tipo = (const char *)sqlite3_column_text(st, 0);
            *is_ong = (tipo && strcmp(tipo, "ong") == 0);
            *usuario_id = sqlite3_column_int(st, 1);
            ok = 1;
        }
        sqlite3_finalize(st);
    }
    return ok;
}

void db_encerrar_sessao(void) {
    if (db) sqlite3_exec(db, "DELETE FROM sessao WHERE id = 1;", NULL, NULL, NULL);
}
