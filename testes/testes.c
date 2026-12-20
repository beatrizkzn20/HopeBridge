#include "../src/db.h"
#include "../src/validacao.h"
#include <sqlite3.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int total = 0, aprovados = 0;
#define TESTE(nome, condicao) do { \
    total++; \
    int ok_ = !!(condicao); \
    printf("[%02d] %s: %s\n", total, (nome), ok_ ? "APROVADO" : "FALHOU"); \
    if (ok_) aprovados++; \
} while (0)

static void preencher_ong(OngInfo *o) {
    memset(o,0,sizeof(*o));
    snprintf(o->razao,sizeof(o->razao),"Instituto Ajuda Teste");
    snprintf(o->cnpj,sizeof(o->cnpj),"12345678000190");
    snprintf(o->categoria,sizeof(o->categoria),"Assistência social");
    snprintf(o->email,sizeof(o->email),"instituto@teste.org");
    snprintf(o->telefone,sizeof(o->telefone),"81999998888");
    snprintf(o->cep,sizeof(o->cep),"50000000");
    snprintf(o->endereco,sizeof(o->endereco),"Rua do Projeto, 100, Recife - PE");
    snprintf(o->descricao,sizeof(o->descricao),"Apoio emergencial e projetos sociais.");
    snprintf(o->pix,sizeof(o->pix),"pix@teste.org");
    snprintf(o->banco,sizeof(o->banco),"Banco de Teste");
    snprintf(o->agencia,sizeof(o->agencia),"1234");
    snprintf(o->conta,sizeof(o->conta),"123456789");
}

int main(void) {
    const char *arquivo="teste_doacoes_temp.db";
    remove(arquivo);
    char backup[128];
    snprintf(backup,sizeof(backup),"%s.antigo.bak",arquivo); remove(backup);
    snprintf(backup,sizeof(backup),"%s.antigo.1.bak",arquivo); remove(backup);

    TESTE("E-mail válido é reconhecido", validar_email_estrito("doador@teste.org"));
    TESTE("E-mail sem domínio é rejeitado", !validar_email_estrito("doador@"));
    TESTE("Contagem ignora quebras de linha", contar_caracteres_sem_quebras("A\nB\r\nC")==3);
    TESTE("Contagem considera caracteres UTF-8 e acentos", contar_caracteres_sem_quebras("ação")==4);
    TESTE("CNPJ é validado somente por 14 dígitos", validar_cnpj("12345678000190"));
    TESTE("CNPJ com 13 dígitos é rejeitado", !validar_cnpj("1234567800019"));
    char moeda_teste[64];
    formatar_moeda(1234.56, moeda_teste, sizeof(moeda_teste));
    TESTE("Valores monetários usam formato brasileiro", strcmp(moeda_teste,"R$ 1.234,56")==0);

    TESTE("Banco SQLite inicializa", db_abrir_arquivo(arquivo));
    DoadorInfo d;
    memset(&d,0,sizeof(d));
    snprintf(d.nome,sizeof(d.nome),"Doador de Teste");
    snprintf(d.tipo,sizeof(d.tipo),"Pessoa Física (CPF)");
    snprintf(d.documento,sizeof(d.documento),"12345678900");
    snprintf(d.email,sizeof(d.email),"doador@teste.org");
    snprintf(d.telefone,sizeof(d.telefone),"81911112222");
    char erro[300]="";
    int doador_id=db_inserir_doador(&d,"Teste@123",erro,sizeof(erro));
    TESTE("Cadastro de doador persiste no banco", doador_id>0);
    int id_login=0; char nome_login[160]="";
    TESTE("Login do doador por e-mail funciona", db_autenticar(0,"doador@teste.org","Teste@123",&id_login,nome_login,sizeof(nome_login)) && id_login==doador_id);
    TESTE("Senha incorreta não autentica", !db_autenticar(0,"doador@teste.org","SenhaErrada@123",NULL,NULL,0));

    OngInfo o; preencher_ong(&o);
    int ong_id=db_inserir_ong(&o,"Teste@123",erro,sizeof(erro));
    TESTE("Cadastro de ONG persiste no banco", ong_id>0);
    TESTE("Perfil da ONG pode ser consultado", db_buscar_ong(ong_id,&o) && strcmp(o.razao,"Instituto Ajuda Teste")==0);

    int doacao1=db_inserir_doacao_detalhada(ong_id,doador_id,100.00,1,"Pessoa Física",erro,sizeof(erro));
    int doacao2=db_inserir_doacao_detalhada(ong_id,doador_id,50.00,0,"Anônimo",erro,sizeof(erro));
    int doacao3=db_inserir_doacao_detalhada(ong_id,doador_id,25.00,1,"Pessoa Jurídica",erro,sizeof(erro));
    TESTE("Pix e cartão podem ser registrados", doacao1>0 && doacao2>0 && doacao3>0);
    DoacaoRegistro lista_ong[8], lista_doador[8];
    int n_lista_ong = db_listar_doacoes_ong(ong_id, lista_ong, 8);
    int n_lista_doador = db_listar_doacoes_doador(doador_id, lista_doador, 8);
    int encontrou_anonima = 0;
    for (int i = 0; i < n_lista_ong; i++)
        if (lista_ong[i].anonima && strcmp(lista_ong[i].entidade, "Doador anônimo") == 0) encontrou_anonima = 1;
    TESTE("Lista visual da ONG recebe registros estruturados e preserva anonimato", n_lista_ong==3 && encontrou_anonima);
    TESTE("Histórico visual do doador recebe suas doações e a ONG correspondente", n_lista_doador==3 && strcmp(lista_doador[0].entidade,"Instituto Ajuda Teste")==0);
    IndicadoresOng indicadores;
    TESTE("Indicadores estruturados alimentam cartões e gráficos", db_indicadores_ong(ong_id,&indicadores) && indicadores.quantidade==3 && indicadores.anonimas==1 && indicadores.pix==2 && indicadores.cartao==1 && indicadores.total>174.99 && indicadores.total<175.01);
    TESTE("Indicadores trazem valores separados por anonimato e método", indicadores.identificadas==2 && indicadores.total_anonimas>49.99 && indicadores.total_anonimas<50.01 && indicadores.total_identificadas>124.99 && indicadores.total_identificadas<125.01 && indicadores.total_pix>124.99 && indicadores.total_pix<125.01 && indicadores.total_cartao>49.99 && indicadores.total_cartao<50.01);
    DoacaoResumoMes meses_teste[6];
    int n_meses_teste=db_evolucao_mensal_ong(ong_id,meses_teste,6);
    TESTE("Evolução mensal agrupa quantidade e valor", n_meses_teste==1 && meses_teste[0].quantidade==3 && meses_teste[0].total>174.99 && meses_teste[0].total<175.01);
    TESTE("Valor zero é rejeitado", db_inserir_doacao_detalhada(ong_id,doador_id,0.0,1,"Pessoa Física",erro,sizeof(erro))==0);
    TESTE("Valor positivo menor que um real é aceito", validar_valor_doacao(0.50,erro,sizeof(erro)));
    TESTE("Texto informativo usa o contexto de doações", strstr(TEXTO_ETICA,"histórico do doador")!=NULL && strstr(TEXTO_ETICA,"famílias")==NULL);
    int qtd=0; double total_doacoes=0;
    TESTE("Resumo da ONG considera somente seus registros", db_resumo_ong(ong_id,&qtd,&total_doacoes) && qtd==3 && total_doacoes>174.99 && total_doacoes<175.01);
    qtd=0; total_doacoes=0;
    TESTE("Resumo do doador considera seu histórico", db_resumo_doador(doador_id,&qtd,&total_doacoes) && qtd==3 && total_doacoes>174.99 && total_doacoes<175.01);

    char relatorio[5000];
    db_texto_indicadores_ong(ong_id,relatorio,sizeof(relatorio));
    TESTE("Relatório calcula percentual de anônimas e Pix", strstr(relatorio,"Doações anônimas: 1 (33.3%)")!=NULL && strstr(relatorio,"Doações via Pix: 2 (66.7%)")!=NULL);
    char historico[10000];
    db_texto_doacoes_doador(doador_id,historico,sizeof(historico));
    TESTE("Histórico do doador identifica ONG e tipo de contribuição", strstr(historico,"Instituto Ajuda Teste")!=NULL && strstr(historico,"Pessoa Jurídica")!=NULL && strstr(historico,"Anônimo")!=NULL);
    char doacoes_ong[10000];
    db_texto_doacoes_ong(ong_id,doacoes_ong,sizeof(doacoes_ong));
    TESTE("Lista da ONG oculta a identidade da contribuição anônima", strstr(doacoes_ong,"Doador anônimo")!=NULL);

    erro[0] = '\0';
    TESTE("E-mail não pode ser compartilhado por dois perfis", !db_atualizar_doador_perfil(doador_id,"Doador de Teste","instituto@teste.org",erro,sizeof(erro)) && strstr(erro,"outra conta")!=NULL);
    TESTE("Perfil do doador pode ser editado", db_atualizar_doador_perfil(doador_id,"Doador Atualizado","novo@teste.org",erro,sizeof(erro)));
    DoadorInfo d2;
    TESTE("Alterações do doador ficam persistidas", db_buscar_doador(doador_id,&d2) && strcmp(d2.nome,"Doador Atualizado")==0 && strcmp(d2.email,"novo@teste.org")==0);
    memset(o.descricao, 'A', 1500);
    o.descricao[1500] = '\0';
    int descricao_salva = db_atualizar_ong(ong_id, &o, erro, sizeof(erro));
    OngInfo ong_descricao_longa;
    TESTE("Descrição institucional de 1.500 caracteres é persistida sem truncamento", descricao_salva && db_buscar_ong(ong_id, &ong_descricao_longa) && strlen(ong_descricao_longa.descricao)==1500);
    snprintf(o.categoria,sizeof(o.categoria),"Educação");
    TESTE("ONG pode editar dados institucionais", db_atualizar_ong(ong_id,&o,erro,sizeof(erro)));
    OngInfo o2;
    TESTE("Edição institucional fica persistida", db_buscar_ong(ong_id,&o2) && strcmp(o2.categoria,"Educação")==0);

    fechar_banco();
    TESTE("Banco pode ser reaberto sem perder registros", db_abrir_arquivo(arquivo) && db_resumo_ong(ong_id,&qtd,&total_doacoes) && qtd==3);
    fechar_banco();
    remove(arquivo);
    snprintf(backup,sizeof(backup),"%s.antigo.bak",arquivo); remove(backup);
    snprintf(backup,sizeof(backup),"%s.antigo.1.bak",arquivo); remove(backup);

    printf("\nResultado: %d/%d testes aprovados.\n",aprovados,total);
    return aprovados==total ? 0 : 1;
}
