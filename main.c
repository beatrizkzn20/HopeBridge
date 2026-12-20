#include <gtk/gtk.h>
#include "src/tela_inicio.h"
#include "src/db.h"
#include "src/seguranca.h"
#include "src/utils.h"
#include <stdio.h>

GtkWidget *window;

static void aplicar_tema_visual(void) {
    GtkCssProvider *css = gtk_css_provider_new();
    const char *folha =
        "window { background-color: #f3f6fa; color: #1f2937; font-family: 'Segoe UI', sans-serif; font-size: 10pt; }"
        "button { padding: 8px 13px; border-radius: 8px; border: 1px solid #d5dee8; background-image: none; background-color: #ffffff; color: #243447; }"
        "button:hover { background-color: #e8f5f2; }"
        "button.logout-button, box.sidebar button.logout-button { color: #12343b; background-color: #ffffff; border: 1px solid #cbd5e1; font-weight: bold; padding: 10px 13px; }"
        "button.logout-button label, box.sidebar button.logout-button label { color: #12343b; }"
        "button.logout-button:hover, box.sidebar button.logout-button:hover { color: #ffffff; background-color: #0f766e; }"
        "button.logout-button:hover label, box.sidebar button.logout-button:hover label { color: #ffffff; }"
        "button.primary-button { background-color: #0f766e; color: #ffffff; border-color: #0f766e; font-weight: bold; }"
        "button.primary-button:hover { background-color: #115e59; }"
        "entry, textview { padding: 7px; border-radius: 6px; border: 1px solid #cbd5e1; background-color: #ffffff; color: #172033; }"
        "box.sidebar { background-color: #153b43; padding: 17px; }"
        "box.sidebar label { color: #f8fafc; }"
        "label.sidebar-title { font-size: 14pt; font-weight: bold; }"
        "label.sidebar-subtitle { color: #b7d7d8; }"
        "box.metric-card { background-color: #ffffff; border: 1px solid #dde6ee; border-radius: 12px; padding: 8px; }"
        "label.metric-caption { color: #64748b; font-size: 9pt; }"
        "label.metric-value { color: #0f766e; font-size: 20pt; font-weight: bold; }"
        "label.page-title { font-size: 22pt; font-weight: bold; color: #12343b; }"
        "label.brand-title { font-size: 15pt; font-weight: bold; color: #14b8a6; }"
        "label.home-brand-title { font-size: 30pt; font-weight: bold; color: #0f766e; }"
        "label.home-slogan { font-size: 18pt; font-weight: bold; color: #12343b; }"
        "box.sidebar label.brand-title { color: #28c9b5; }"
        "label.page-subtitle { color: #64748b; }"
        "label.section-title { font-size: 12pt; font-weight: bold; color: #12343b; }"
        "box.info-card, box.transaction-card { background-color: #ffffff; border: 1px solid #dce5ed; border-radius: 10px; padding: 12px; }"
        "label.info-caption { color: #64748b; font-size: 9pt; font-weight: bold; }"
        "label.info-value { color: #1e293b; font-size: 10pt; }"
        "label.transaction-title { color: #12343b; font-size: 11pt; font-weight: bold; }"
        "label.transaction-value { color: #0f766e; font-size: 15pt; font-weight: bold; }"
        "label.eyebrow { color: #0f766e; font-size: 9pt; font-weight: bold; }"
        "label.empty-state { color: #64748b; padding: 28px; }"
        "levelbar.report-bar trough { min-height: 10px; border-radius: 5px; background-color: #e2e8f0; }"
        "levelbar.report-bar block { min-height: 10px; border-radius: 5px; background-color: #0f766e; }"
        "frame { border-color: #d9e2eb; }"
        "notebook header { background-color: #eeeae6; }";
    gtk_css_provider_load_from_data(css, folha, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);
}

int main(int argc, char *argv[]) {
    gtk_init(&argc, &argv);
    aplicar_tema_visual();
    seguranca_iniciar();

    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "HopeBridge");
    char *logo_app = g_build_filename(db_pasta_app(), "assets", "hopebridge_logo.png", NULL);
    gtk_window_set_icon_from_file(GTK_WINDOW(window), logo_app, NULL);
    g_free(logo_app);
    gtk_window_set_default_size(GTK_WINDOW(window), 1000, 700);
    gtk_window_set_resizable(GTK_WINDOW(window), TRUE);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    /* Abre (ou cria/migra) o banco na pasta de dados; no uso de desenvolvimento, fica ao lado do executável. */
    if (!inicializar_banco()) {
        char msg[700];
        snprintf(msg, sizeof(msg), "Não foi possível abrir o banco de dados:\n%s", db_ultimo_erro());
        mostrar_mensagem(GTK_MESSAGE_ERROR, msg);
        return 1;
    }

    inicializar_gerenciador_telas(window);

    gtk_widget_show_all(window);
    gtk_main();

    fechar_banco();
    return 0;
}
