#include "utils.h"
#include "db.h"
#include "indicadores.h"
#include "tela_inicio.h"
#include <ctype.h>
#include <string.h>
#include <stdio.h>

/* --- NAVEGAÇÃO E CABEÇALHO --- */

static void on_btn_voltar_clicked(GtkButton *button, gpointer user_data) {
    const char *tela_destino = (const char *)user_data;
    navegar_para(tela_destino, NULL);
}

GtkWidget* criar_cabecalho_com_voltar(const char *tela_destino, GtkWidget *conteudo_centro) {
    GtkWidget *vbox_main = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *header_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);

    GtkWidget *btn_voltar = gtk_button_new_with_label("Voltar");
    g_signal_connect_data(btn_voltar, "clicked", G_CALLBACK(on_btn_voltar_clicked), (gpointer)tela_destino, NULL, 0);

    gtk_box_pack_start(GTK_BOX(header_bar), btn_voltar, FALSE, FALSE, 10);
    gtk_box_pack_start(GTK_BOX(vbox_main), header_bar, FALSE, FALSE, 5);

    if (conteudo_centro) {
        gtk_box_pack_start(GTK_BOX(vbox_main), conteudo_centro, TRUE, TRUE, 0);
    }

    return vbox_main;
}

/* --- FILTROS DE ENTRADA E LIMPEZA --- */

void aplicar_filtro_apenas_letras(GtkEditable *editable, const char *text, int length, int *position, gpointer user_data) {
    /* Aceita letras (inclusive acentuadas), espaço, hífen e apóstrofo. Trabalha em UTF-8. */
    const char *p = text;
    const char *fim = (length < 0) ? text + strlen(text) : text + length;
    while (p < fim) {
        gunichar c = g_utf8_get_char(p);
        if (!g_unichar_isalpha(c) && c != ' ' && c != '-' && c != '\'') {
            g_signal_stop_emission_by_name(editable, "insert-text");
            return;
        }
        p = g_utf8_next_char(p);
    }
}

/* --- AJUSTE ASSÍNCRONO DO CURSOR VIA GLIB IDLE --- */

typedef struct {
    GtkEditable *editable;
    GCallback callback;
    char formatado[30];
} MascaraData;

static gboolean posicionar_cursor_idle(gpointer user_data) {
    MascaraData *data = (MascaraData *)user_data;
    
    g_signal_handlers_block_by_func(data->editable, data->callback, NULL);
    gtk_entry_set_text(GTK_ENTRY(data->editable), data->formatado);
    gtk_editable_set_position(data->editable, -1);
    g_signal_handlers_unblock_by_func(data->editable, data->callback, NULL);

    g_object_unref(data->editable);
    g_free(data);
    return G_SOURCE_REMOVE;
}

static void agendar_reformatacao(GtkEditable *editable, const char *formatado, GCallback callback) {
    MascaraData *data = g_new0(MascaraData, 1);
    data->editable = g_object_ref(editable);
    data->callback = callback;
    strncpy(data->formatado, formatado, sizeof(data->formatado) - 1);

    g_idle_add(posicionar_cursor_idle, data);
}

/* --- MÁSCARAS DE FORMATAÇÃO --- */

void aplicar_mascara_cpf(GtkEditable *editable, gpointer user_data) {
    const char *texto = gtk_entry_get_text(GTK_ENTRY(editable));
    char digitos[20];
    remover_formatacao_numerica(texto, digitos, sizeof(digitos));
    if (strlen(digitos) > 11) digitos[11] = '\0';

    char formatado[20] = "";
    int len = strlen(digitos), pos = 0;
    for (int i = 0; i < len; i++) {
        if (i == 3 || i == 6) formatado[pos++] = '.';
        if (i == 9) formatado[pos++] = '-';
        formatado[pos++] = digitos[i];
    }
    formatado[pos] = '\0';

    agendar_reformatacao(editable, formatado, G_CALLBACK(aplicar_mascara_cpf));
}

void aplicar_mascara_cnpj(GtkEditable *editable, gpointer user_data) {
    const char *texto = gtk_entry_get_text(GTK_ENTRY(editable));
    char digitos[20];
    remover_formatacao_numerica(texto, digitos, sizeof(digitos));
    if (strlen(digitos) > 14) digitos[14] = '\0';

    char formatado[25] = "";
    int len = strlen(digitos), pos = 0;
    for (int i = 0; i < len; i++) {
        if (i == 2 || i == 5) formatado[pos++] = '.';
        if (i == 8) formatado[pos++] = '/';
        if (i == 12) formatado[pos++] = '-';
        formatado[pos++] = digitos[i];
    }
    formatado[pos] = '\0';

    agendar_reformatacao(editable, formatado, G_CALLBACK(aplicar_mascara_cnpj));
}

void aplicar_mascara_telefone(GtkEditable *editable, gpointer user_data) {
    const char *texto = gtk_entry_get_text(GTK_ENTRY(editable));
    char digitos[20];
    remover_formatacao_numerica(texto, digitos, sizeof(digitos));
    if (strlen(digitos) > 11) digitos[11] = '\0';

    char formatado[25] = "";
    int len = strlen(digitos), pos = 0;
    
    if (len > 0) formatado[pos++] = '(';
    for (int i = 0; i < len; i++) {
        if (i == 2) { 
            formatado[pos++] = ')'; 
            formatado[pos++] = ' '; 
        }
        if (len == 11 && i == 7) formatado[pos++] = '-';
        else if (len < 11 && i == 6) formatado[pos++] = '-';
        formatado[pos++] = digitos[i];
    }
    formatado[pos] = '\0';

    agendar_reformatacao(editable, formatado, G_CALLBACK(aplicar_mascara_telefone));
}

void aplicar_mascara_cep(GtkEditable *editable, gpointer user_data) {
    const char *texto = gtk_entry_get_text(GTK_ENTRY(editable));
    char digitos[20];
    remover_formatacao_numerica(texto, digitos, sizeof(digitos));
    if (strlen(digitos) > 8) digitos[8] = '\0';

    char formatado[20] = "";
    int len = strlen(digitos), pos = 0;
    for (int i = 0; i < len; i++) {
        if (i == 5) formatado[pos++] = '-';
        formatado[pos++] = digitos[i];
    }
    formatado[pos] = '\0';

    agendar_reformatacao(editable, formatado, G_CALLBACK(aplicar_mascara_cep));
}

void aplicar_mascara_agencia(GtkEditable *editable, gpointer user_data) {
    const char *texto = gtk_entry_get_text(GTK_ENTRY(editable));
    char digitos[20];
    remover_formatacao_numerica(texto, digitos, sizeof(digitos));
    if (strlen(digitos) > 4) digitos[4] = '\0';

    agendar_reformatacao(editable, digitos, G_CALLBACK(aplicar_mascara_agencia));
}

void aplicar_mascara_conta(GtkEditable *editable, gpointer user_data) {
    const char *texto = gtk_entry_get_text(GTK_ENTRY(editable));
    char digitos[20];
    remover_formatacao_numerica(texto, digitos, sizeof(digitos));
    if (strlen(digitos) > 9) digitos[9] = '\0';

    char formatado[20] = "";
    int len = strlen(digitos), pos = 0;
    for (int i = 0; i < len; i++) {
        if (i == 8) formatado[pos++] = '-';
        formatado[pos++] = digitos[i];
    }
    formatado[pos] = '\0';

    agendar_reformatacao(editable, formatado, G_CALLBACK(aplicar_mascara_conta));
}

void aplicar_mascara_numeros(GtkEditable *editable, gpointer user_data) {
    const char *texto = gtk_entry_get_text(GTK_ENTRY(editable));
    char digitos[50];
    remover_formatacao_numerica(texto, digitos, sizeof(digitos));
    agendar_reformatacao(editable, digitos, G_CALLBACK(aplicar_mascara_numeros));
}

/* --- SEGURANÇA E AUXILIARES --- */

void toggle_password_visibility(GtkToggleButton *button, gpointer user_data) {
    GtkEntry *entry = GTK_ENTRY(user_data);
    gboolean active = gtk_toggle_button_get_active(button);
    gtk_entry_set_visibility(entry, active);
}

void atualizar_label_status(GtkWidget *label, int ok, const char *texto) {
    if (!label) return;
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "%s %s", ok ? "✅" : "❌", texto);
    gtk_label_set_text(GTK_LABEL(label), buffer);
}

/* --- COMPONENTES DE INTERFACE REUTILIZÁVEIS --- */

extern GtkWidget *window;

void mostrar_mensagem(GtkMessageType tipo, const char *texto) {
    GtkWidget *dlg = gtk_message_dialog_new(GTK_WINDOW(window), GTK_DIALOG_MODAL, tipo, GTK_BUTTONS_OK, "%s", texto);
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}

int confirmar_acao(const char *texto) {
    GtkWidget *dlg = gtk_message_dialog_new(GTK_WINDOW(window), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_YES_NO, "%s", texto);
    int resp = gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
    return resp == GTK_RESPONSE_YES;
}

GtkWidget* criar_caixa_texto(GtkWidget **textview_out, int altura_min) {
    GtkWidget *tv = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(tv), FALSE);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(tv), TRUE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(tv), 8);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(tv), 8);

    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_widget_set_size_request(sc, -1, altura_min);
    gtk_widget_set_vexpand(sc, TRUE);
    gtk_container_add(GTK_CONTAINER(sc), tv);
    if (textview_out) *textview_out = tv;
    return sc;
}

void definir_texto(GtkWidget *textview, const char *texto) {
    GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(textview));
    gtk_text_buffer_set_text(buf, texto ? texto : "", -1);
}

char* ler_texto_view(GtkWidget *textview) {
    GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(textview));
    GtkTextIter ini, fim;
    gtk_text_buffer_get_bounds(buf, &ini, &fim);
    return gtk_text_buffer_get_text(buf, &ini, &fim, FALSE);   /* liberar com g_free */
}


typedef struct {
    GtkWidget *contador;
    int limite;
    gboolean ajustando;
} ContadorTextoData;

static void atualizar_contador_texto(GtkTextBuffer *buffer, gpointer user_data) {
    ContadorTextoData *data = (ContadorTextoData *)user_data;
    if (!data || data->ajustando) return;
    GtkTextIter inicio, fim;
    gtk_text_buffer_get_bounds(buffer, &inicio, &fim);
    char *texto = gtk_text_buffer_get_text(buffer, &inicio, &fim, FALSE);
    int total = contar_caracteres_sem_quebras(texto);
    g_free(texto);

    /* Se houve colagem ou inserção acima do limite, remove caracteres do fim,
       preservando quebras de linha, até respeitar o limite de conteúdo. */
    if (total > data->limite) {
        data->ajustando = TRUE;
        while (total > data->limite) {
            gtk_text_buffer_get_end_iter(buffer, &fim);
            GtkTextIter anterior = fim;
            gboolean encontrou = FALSE;
            while (gtk_text_iter_backward_char(&anterior)) {
                gunichar c = gtk_text_iter_get_char(&anterior);
                if (c != '\n' && c != '\r') { encontrou = TRUE; break; }
            }
            if (!encontrou) break;
            GtkTextIter fim_caractere = anterior;
            gtk_text_iter_forward_char(&fim_caractere);
            gtk_text_buffer_delete(buffer, &anterior, &fim_caractere);
            gtk_text_buffer_get_bounds(buffer, &inicio, &fim);
            texto = gtk_text_buffer_get_text(buffer, &inicio, &fim, FALSE);
            total = contar_caracteres_sem_quebras(texto);
            g_free(texto);
        }
        data->ajustando = FALSE;
    }
    char legenda[80];
    snprintf(legenda, sizeof(legenda), "%d / %d caracteres", total, data->limite);
    if (data->contador && GTK_IS_LABEL(data->contador))
        gtk_label_set_text(GTK_LABEL(data->contador), legenda);
}

void configurar_contador_texto(GtkWidget *textview, GtkWidget *contador, int limite) {
    if (!textview || !GTK_IS_TEXT_VIEW(textview) || !contador || !GTK_IS_LABEL(contador) || limite < 1) return;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(textview));
    ContadorTextoData *data = g_new0(ContadorTextoData, 1);
    data->contador = contador;
    data->limite = limite;
    g_object_set_data_full(G_OBJECT(buffer), "hopebridge-contador-texto", data, g_free);
    g_signal_connect(buffer, "changed", G_CALLBACK(atualizar_contador_texto), data);
    atualizar_contador_texto(buffer, data);
}

GtkWidget* criar_logo_hopebridge(int tamanho) {
    if (tamanho < 16) tamanho = 16;
    char *caminho = g_build_filename(db_pasta_app(), "assets", "hopebridge_logo.png", NULL);
    GError *erro = NULL;
    GdkPixbuf *pixbuf = gdk_pixbuf_new_from_file_at_scale(caminho, tamanho, tamanho, TRUE, &erro);
    g_free(caminho);
    GtkWidget *imagem;
    if (pixbuf) {
        imagem = gtk_image_new_from_pixbuf(pixbuf);
        g_object_unref(pixbuf);
    } else {
        if (erro) g_error_free(erro);
        imagem = gtk_image_new();
        gtk_widget_set_size_request(imagem, tamanho, tamanho);
    }
    return imagem;
}

GtkWidget* criar_titulo_pagina(const char *texto) {
    GtkWidget *lbl = gtk_label_new(NULL);
    char *esc = g_markup_escape_text(texto, -1);
    char *mk = g_strdup_printf("<span size='x-large' weight='bold'>%s</span>", esc);
    gtk_label_set_markup(GTK_LABEL(lbl), mk);
    g_free(esc);
    g_free(mk);
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    return lbl;
}

GtkWidget* criar_pagina(const char *titulo, GtkWidget *conteudo) {
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 16);
    gtk_box_pack_start(GTK_BOX(vbox), criar_titulo_pagina(titulo), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), conteudo, TRUE, TRUE, 0);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(sc), vbox);
    return sc;
}

GtkWidget* criar_pagina_etica(void) {
    GtkWidget *tv;
    GtkWidget *sc = criar_caixa_texto(&tv, 300);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(tv), FALSE);
    definir_texto(tv, TEXTO_ETICA);
    return sc;
}

typedef struct {
    int ong_id;
    int indice;
} FotoBotaoData;

typedef struct {
    GtkWidget *janela;
    GtkWidget *imagem;
    char caminhos[MAX_FOTOS][TAM_CAMINHO];
    int quantidade;
    int indice;
} GaleriaFotos;

static void galeria_atualizar(GaleriaFotos *g) {
    if (!g || g->indice < 0 || g->indice >= g->quantidade) return;
    char *completo = g_build_filename(db_pasta_app(), g->caminhos[g->indice], NULL);
    GError *erro = NULL;
    GdkPixbuf *pb = gdk_pixbuf_new_from_file_at_scale(completo, 1000, 720, TRUE, &erro);
    g_free(completo);
    if (pb) {
        gtk_image_set_from_pixbuf(GTK_IMAGE(g->imagem), pb);
        g_object_unref(pb);
    } else {
        gtk_image_set_from_icon_name(GTK_IMAGE(g->imagem), "image-missing", GTK_ICON_SIZE_DIALOG);
        g_clear_error(&erro);
    }
    char titulo[100];
    snprintf(titulo, sizeof(titulo), "Fotos da ONG — %d de %d", g->indice + 1, g->quantidade);
    gtk_window_set_title(GTK_WINDOW(g->janela), titulo);
}

static void galeria_anterior(GtkButton *b, gpointer data) {
    GaleriaFotos *g = data;
    if (g->quantidade > 0) { g->indice = (g->indice + g->quantidade - 1) % g->quantidade; galeria_atualizar(g); }
}
static void galeria_proxima(GtkButton *b, gpointer data) {
    GaleriaFotos *g = data;
    if (g->quantidade > 0) { g->indice = (g->indice + 1) % g->quantidade; galeria_atualizar(g); }
}
static void galeria_destruida(GtkWidget *w, gpointer data) { g_free(data); }

static void foto_botao_data_free(gpointer data, GClosure *closure) { (void)closure; g_free(data); }

static void abrir_galeria(GtkButton *b, gpointer data) {
    FotoBotaoData *bd = data;
    GaleriaFotos *g = g_new0(GaleriaFotos, 1);
    g->quantidade = db_listar_fotos(bd->ong_id, g->caminhos, MAX_FOTOS);
    if (g->quantidade <= 0) { g_free(g); return; }
    g->indice = bd->indice < g->quantidade ? bd->indice : 0;
    g->janela = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(g->janela), 950, 760);
    gtk_window_set_position(GTK_WINDOW(g->janela), GTK_WIN_POS_CENTER_ON_PARENT);
    gtk_window_set_modal(GTK_WINDOW(g->janela), TRUE);
    GtkWidget *conteudo = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(conteudo), 14);
    g->imagem = gtk_image_new();
    gtk_widget_set_vexpand(g->imagem, TRUE);
    gtk_box_pack_start(GTK_BOX(conteudo), g->imagem, TRUE, TRUE, 0);
    GtkWidget *linha = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *anterior = gtk_button_new_with_label("‹ Anterior");
    GtkWidget *proxima = gtk_button_new_with_label("Próxima ›");
    GtkWidget *fechar = gtk_button_new_with_label("Fechar");
    g_signal_connect(anterior, "clicked", G_CALLBACK(galeria_anterior), g);
    g_signal_connect(proxima, "clicked", G_CALLBACK(galeria_proxima), g);
    g_signal_connect_swapped(fechar, "clicked", G_CALLBACK(gtk_widget_destroy), g->janela);
    gtk_box_pack_start(GTK_BOX(linha), anterior, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(linha), proxima, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(linha), fechar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(conteudo), linha, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(g->janela), conteudo);
    g_signal_connect(g->janela, "destroy", G_CALLBACK(galeria_destruida), g);
    galeria_atualizar(g);
    gtk_widget_show_all(g->janela);
}

void exibir_fotos_ong(GtkWidget *caixa, int ong_id, int lado) {
    gtk_container_foreach(GTK_CONTAINER(caixa), (GtkCallback)gtk_widget_destroy, NULL);
    char fotos[MAX_FOTOS][TAM_CAMINHO];
    int n = db_listar_fotos(ong_id, fotos, MAX_FOTOS);
    for (int i = 0; i < n; i++) {
        char *completo = g_build_filename(db_pasta_app(), fotos[i], NULL);
        if (!g_file_test(completo, G_FILE_TEST_IS_REGULAR)) { g_free(completo); continue; }
        GError *erro = NULL;
        GdkPixbuf *pb = gdk_pixbuf_new_from_file_at_scale(completo, lado, lado, TRUE, &erro);
        g_free(completo);
        if (!pb) { g_clear_error(&erro); continue; }
        GtkWidget *botao = gtk_button_new();
        GtkWidget *img = gtk_image_new_from_pixbuf(pb);
        g_object_unref(pb);
        gtk_container_add(GTK_CONTAINER(botao), img);
        gtk_widget_set_tooltip_text(botao, "Abrir foto e navegar pela galeria");
        FotoBotaoData *bd = g_new0(FotoBotaoData, 1);
        bd->ong_id = ong_id; bd->indice = i;
        g_signal_connect_data(botao, "clicked", G_CALLBACK(abrir_galeria), bd, foto_botao_data_free, 0);
        gtk_box_pack_start(GTK_BOX(caixa), botao, FALSE, FALSE, 4);
    }
    if (n == 0) gtk_box_pack_start(GTK_BOX(caixa), gtk_label_new("Nenhuma foto cadastrada"), FALSE, FALSE, 0);
    gtk_widget_show_all(caixa);
}
