// lucifer/ui.cpp — implementasi GUI Lucifer Linux.
//
// Prinsip: GUI ini tipis. Semua logika Growtopia tetap di Python
// (lucifer.web). Aplikasi menyalakan server lokal lalu bicara JSON lewat
// HTTP loopback, jadi tak ada protokol yang ditulis dua kali.

#include "ui.h"

#include <gtk/gtk.h>

#include <csignal>
#include <unistd.h>

#include <gdk-pixbuf/gdk-pixbuf.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <vector>

namespace lucifer {

// ---------------------------------------------------------------- JSON ---
std::string jstr(JsonObject *o, const char *k) {
    if (!o || !json_object_has_member(o, k)) return "";
    JsonNode *n = json_object_get_member(o, k);
    if (!n || JSON_NODE_HOLDS_NULL(n)) return "";
    if (JSON_NODE_HOLDS_VALUE(n)) {
        GType t = json_node_get_value_type(n);
        if (t == G_TYPE_STRING) return json_node_get_string(n);
        if (t == G_TYPE_BOOLEAN) return json_node_get_boolean(n) ? "true" : "false";
        if (t == G_TYPE_INT64) {
            char b[32];
            std::snprintf(b, sizeof b, "%" G_GINT64_FORMAT, json_node_get_int(n));
            return b;
        }
        if (t == G_TYPE_DOUBLE) {
            char b[32];
            std::snprintf(b, sizeof b, "%.0f", json_node_get_double(n));
            return b;
        }
    }
    return "";
}

long jint(JsonObject *o, const char *k) {
    if (!o || !json_object_has_member(o, k)) return 0;
    JsonNode *n = json_object_get_member(o, k);
    if (!n || !JSON_NODE_HOLDS_VALUE(n)) return 0;
    GType t = json_node_get_value_type(n);
    if (t == G_TYPE_INT64) return static_cast<long>(json_node_get_int(n));
    if (t == G_TYPE_DOUBLE) return static_cast<long>(json_node_get_double(n));
    if (t == G_TYPE_STRING) return std::atol(json_node_get_string(n));
    if (t == G_TYPE_BOOLEAN) return json_node_get_boolean(n) ? 1 : 0;
    return 0;
}

bool jbool(JsonObject *o, const char *k) {
    if (!o || !json_object_has_member(o, k)) return false;
    JsonNode *n = json_object_get_member(o, k);
    if (!n || !JSON_NODE_HOLDS_VALUE(n)) return false;
    GType t = json_node_get_value_type(n);
    if (t == G_TYPE_BOOLEAN) return json_node_get_boolean(n);
    if (t == G_TYPE_INT64) return json_node_get_int(n) != 0;
    return false;
}

JsonObject *jobj(JsonNode *n) {
    return (n && JSON_NODE_HOLDS_OBJECT(n)) ? json_node_get_object(n) : nullptr;
}

// ----------------------------------------------------------------- CSS ---
static const char *kCss = R"CSS(
* {
  font-family: Cantarell, "Noto Sans", "DejaVu Sans", sans-serif;
  font-size: 13px;
  -gtk-outline-radius: 6px;
}
window, .background { background-color: #0f1117; color: #e6eaf2; }

headerbar {
  background-image: none;
  background-color: #151922;
  border-bottom: 1px solid #262e3f;
  box-shadow: none;
  min-height: 46px;
  padding: 0 10px;
}
headerbar .title { font-weight: 700; letter-spacing: .6px; color: #e6eaf2; }
headerbar .subtitle { color: #8490a6; font-size: 11px; }

headerbar button.titlebutton {
  background-image: none;
  background-color: transparent;
  border: none;
  border-radius: 6px;
  box-shadow: none;
  color: #8b93a1;
  padding: 4px 8px;
  min-width: 18px;
  min-height: 18px;
}
headerbar button.titlebutton:hover { background-color: #262e3f; color: #e6eaf2; }
headerbar button.titlebutton.close:hover { background-color: #ef4444; color: #ffffff; }

#brand { font-weight: 800; font-size: 15px; letter-spacing: 2px; color: #e5484d; }
#botjudul { font-size: 16px; font-weight: 800; color: #ffffff; }
#brand span { color: #e6eaf2; font-weight: 600; letter-spacing: .4px; }
#statuspill {
  background-color: #1a1f2b;
  border: 1px solid #283042;
  border-radius: 99px;
  padding: 3px 12px;
  font-size: 11.5px;
  color: #8b93a1;
}
.status-online { color: #22c55e; }

/* ---- notebook ---- */
notebook > header {
  background-color: #151922;
  border-bottom: 1px solid #262e3f;
  border-radius: 0;
  padding: 0 8px;
}
notebook > header > tabs > tab {
  background-color: transparent;
  background-image: none;
  border: none;
  border-radius: 0;
  border-bottom: 2px solid transparent;
  box-shadow: none;
  padding: 10px 18px;
  color: #8490a6;
  font-weight: 600;
  font-size: 12.5px;
}
notebook > header > tabs > tab:hover { color: #e6eaf2; background-color: #1a1f2b; }
notebook > header > tabs > tab:checked {
  color: #ffffff;
  border-bottom: 2px solid #e5484d;
  background-color: #1a1f2b;
}
notebook stack { background-color: #0f1117; }

/* ---- kartu ---- */
.pane { padding: 14px; }
.card {
  background-color: #151922;
  border: 1px solid #262e3f;
  border-radius: 10px;
  padding: 14px 16px;
}
.cardtitle {
  font-size: 10.5px;
  font-weight: 700;
  letter-spacing: 1.4px;
  color: #7c889d;
}

/* ---- sidebar list ---- */
list { background-color: #151922; color: #cbd5e1; }
list row {
  padding: 7px 12px;
  border-radius: 6px;
  margin: 1px 6px;
}
list row:hover { background-color: #1e2534; color: #ffffff; }
list row:selected {
  background-color: #26181c;
  color: #ffffff;
  border-left: 3px solid #e5484d;
}
paned > separator { background-color: #262e3f; min-width: 1px; }

/* ---- tombol ---- */
button {
  background-image: none;
  background-color: #1e2432;
  border: 1px solid #2f394d;
  border-radius: 7px;
  color: #e2e8f0;
  padding: 6px 14px;
  font-weight: 600;
  font-size: 12.5px;
  box-shadow: none;
  text-shadow: none;
}
button:hover { background-color: #283042; border-color: #3f4c66; color: #ffffff; }
button:active { background-color: #171c26; }
button.primary { background-color: #e5484d; border-color: #e5484d; color: #ffffff; }
button.primary:hover { background-color: #f05a5f; border-color: #f05a5f; }
button.start { background-color: #16a34a; border-color: #16a34a; color: #ffffff; }
button.start:hover { background-color: #22c55e; border-color: #22c55e; }
button.ghost { background-color: transparent; border-color: #2f394d; color: #94a3b8; }
button.ghost:hover { color: #ffffff; background-color: #1e2432; }
button.danger { background-color: #7f1d1d; border-color: #991b1b; color: #fecaca; }
button.danger:hover { background-color: #dc2626; border-color: #ef4444; color: #ffffff; }
button.flat { background-color: transparent; border: none; padding: 4px 8px; }

entry, searchentry, spinbutton {
  background-image: none;
  background-color: #0f1117;
  border: 1px solid #283042;
  border-radius: 7px;
  color: #e6eaf2;
  padding: 5px 10px;
  min-height: 24px;
  box-shadow: none;
}
entry:focus, searchentry:focus, spinbutton:focus-within { border-color: #e5484d; }
entry placeholder { color: #5c6673; }
switch {
  background-color: #283042;
  border: 1px solid #374151;
  border-radius: 99px;
  min-width: 44px;
  min-height: 22px;
}
switch:checked { background-color: #e5484d; border-color: #e5484d; }
switch slider { background-color: #f8fafc; border-radius: 99px; min-width: 18px; min-height: 18px; }

/* ---- tabel ---- */
treeview.view {
  background-color: #101318;
  color: #cfd5de;
  border: none;
}
treeview.view:hover { background-color: #161b22; }
treeview.view:selected { background-color: #25303d; color: #ffffff; }
treeview.view header button {
  background-color: #171b21;
  border: none;
  border-bottom: 1px solid #262c35;
  border-right: 1px solid #1d232b;
  border-radius: 0;
  color: #7b8493;
  font-size: 11px;
  font-weight: 700;
  letter-spacing: .8px;
  padding: 6px 8px;
}
treeview.view header button:hover { color: #ffffff; }
scrolledwindow { border: 1px solid #232931; border-radius: 8px; background-color: #101318; }

/* ---- teks ---- */
textview, textview text {
  background-color: #0a0c0f;
  color: #c3cbd6;
  font-family: "DejaVu Sans Mono", monospace;
  font-size: 12px;
}
.dim { color: #6f7885; font-size: 11.5px; }
.invoff { background-color: #161a20; border: 1px solid #262d36; border-radius: 8px; }
.invon { background-color: #1d2129; border: 1px solid #e01b2e; border-radius: 8px; }
.invjml { color: #ffffff; font-size: 11px; font-weight: 800;
          background-color: rgba(0,0,0,0.65); padding: 0 3px; border-radius: 3px; }
.mapbingkai { background-color: #0b0e12; border: 1px solid #222831; border-radius: 10px; }
button.tileoff { background-color: #1b2027; border: 1px solid #2c333d; border-radius: 3px; min-width: 0; min-height: 0; padding: 0; }
button.tileoff:hover { background-color: #232a33; }
button.tileon { background-color: #e01b2e; border: 1px solid #e01b2e; border-radius: 3px; min-width: 0; min-height: 0; padding: 0; }
.mono { font-family: "DejaVu Sans Mono", monospace; }
.pill {
  border-radius: 99px;
  padding: 1px 9px;
  font-size: 10.5px;
  font-weight: 700;
}
.ok { color: #3fb950; }
.warn { color: #d29922; }
.bad { color: #f85149; }

.empty-title { font-size: 14px; font-weight: 700; color: #6f7885; }

separator { background-color: #232931; min-height: 1px; }

switch {
  background-image: none;
  background-color: #232931;
  border-radius: 99px;
  border: 1px solid #2f3742;
  min-width: 44px;
  min-height: 24px;
  box-shadow: none;
}
switch:checked { background-image: none; background-color: #e5484d; border-color: #e5484d; }
switch slider {
  background-image: none;
  background-color: #59616e;
  border: none;
  border-radius: 99px;
  min-width: 18px;
  min-height: 18px;
  box-shadow: none;
}
switch:checked slider { background-image: none; background-color: #ffffff; }

progressbar trough { background-color: #171b21; border-radius: 99px; min-height: 6px; }
progressbar progress { background-color: #e5484d; border-radius: 99px; min-height: 6px; }

/* ---- sidebar mod menu ---- */
list.navrow, row.navrow { background-color: transparent; }
/* judul grup (Automation / World): tidak bisa dipilih, jadi jangan
   diberi hover/sorotan seperti baris fitur. */
list > row:nth-child(n) label.sectitle {
  color: #6b7482;
  font-size: 10.5px;
  font-weight: 700;
  letter-spacing: 0.7px;
}
row:selected label.sectitle { color: #6b7482; }
list { background-color: transparent; }
list > row {
  border-radius: 7px;
  border: 1px solid transparent;
  color: #9aa3b0;
  font-size: 12.5px;
  font-weight: 600;
}
list > row:hover { background-color: #1b1f26; color: #ffffff; }
list > row:selected {
  background-color: #24181b;
  border: 1px solid #4a2226;
  color: #ff8c90;
}
scrolledwindow.plain { border: none; background-color: transparent; }
spinbutton { background-image: none; background-color: #101318;
  border: 1px solid #262c35; border-radius: 7px; color: #e7e9ee; }
spinbutton:focus { border-color: #e5484d; }
combobox button { background-color: #101318; border: 1px solid #262c35;
  border-radius: 7px; color: #e7e9ee; }

.dialog { background-color: #14171c; }
.dialog .dim { color: #79828f; }
)CSS";

// --------------------------------------------------------------- App ---
App::App(std::string base, bool spawn, std::string repo, int port)
    : http_(std::move(base)), spawn_(spawn), repo_(std::move(repo)), port_(port) {}

void App::apply_css() {
    GtkCssProvider *p = gtk_css_provider_new();
    GError *err = nullptr;
    gtk_css_provider_load_from_data(p, kCss, -1, &err);
    if (err) {
        std::fprintf(stderr, "CSS: %s\n", err->message);
        g_error_free(err);
    }
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(p),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(p);
}

GtkWidget *App::toolbtn(const char *label, GCallback cb, const char *cls) {
    GtkWidget *b = gtk_button_new_with_label(label);
    if (cls) {
        GtkStyleContext *c = gtk_widget_get_style_context(b);
        for (auto tok = std::strtok(strdup(cls), " "); tok; tok = std::strtok(nullptr, " "))
            gtk_style_context_add_class(c, tok);
    }
    if (cb) g_signal_connect(b, "clicked", cb, this);
    return b;
}

GtkWidget *App::card(const char *title, GtkWidget *child) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    GtkStyleContext *c = gtk_widget_get_style_context(box);
    gtk_style_context_add_class(c, "card");
    if (title) {
        GtkWidget *l = gtk_label_new(title);
        gtk_widget_set_halign(l, GTK_ALIGN_START);
        GtkStyleContext *lc = gtk_widget_get_style_context(l);
        gtk_style_context_add_class(lc, "cardtitle");
        gtk_box_pack_start(GTK_BOX(box), l, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(box), child, TRUE, TRUE, 0);
    return box;
}

GtkWidget *App::field(const char *label, GtkWidget *w) {
    GtkWidget *b = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *l = gtk_label_new(label);
    gtk_widget_set_halign(l, GTK_ALIGN_START);
    GtkStyleContext *c = gtk_widget_get_style_context(l);
    gtk_style_context_add_class(c, "dim");
    gtk_box_pack_start(GTK_BOX(b), l, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(b), w, FALSE, FALSE, 0);
    return b;
}

// --------------------------------------------------------------- Bots ---
static void add_col(GtkWidget *view, const char *title, int idx, int width) {
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    g_object_set(r, "xpad", 8, "ypad", 5, nullptr);
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(
        title, r, "text", idx, nullptr);
    gtk_tree_view_column_set_resizable(c, TRUE);
    gtk_tree_view_column_set_min_width(c, width);
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), c);
}

GtkWidget *App::tab_bots() {
    GtkWidget *body = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_paned_set_position(GTK_PANED(body), 255);

    // ---- Left Fleet Sidebar ----
    GtkWidget *fleet_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(fleet_box), "pane");
    gtk_widget_set_size_request(fleet_box, 240, -1);

    GtkWidget *fhdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *flbl = gtk_label_new("FLEET");
    gtk_style_context_add_class(gtk_widget_get_style_context(flbl), "cardtitle");
    gtk_widget_set_halign(flbl, GTK_ALIGN_START);
    fleet_count_ = gtk_label_new("0 bots");
    gtk_style_context_add_class(gtk_widget_get_style_context(fleet_count_), "dim");
    gtk_widget_set_halign(fleet_count_, GTK_ALIGN_END);
    gtk_box_pack_start(GTK_BOX(fhdr), flbl, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(fhdr), fleet_count_, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(fleet_box), fhdr, FALSE, FALSE, 0);

    GtkWidget *b_add_top = toolbtn("+ Add Bot", G_CALLBACK(on_add_bot), "primary");
    gtk_widget_set_hexpand(b_add_top, TRUE);
    gtk_box_pack_start(GTK_BOX(fleet_box), b_add_top, FALSE, FALSE, 0);

    GtkWidget *srow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    search_bots_ = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(search_bots_), "Search bots");
    g_signal_connect(search_bots_, "search-changed", G_CALLBACK(on_refresh), this);
    gtk_box_pack_start(GTK_BOX(srow), search_bots_, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(srow), toolbtn("Clear", G_CALLBACK(+[](GtkButton *, gpointer self) {
        auto *a = static_cast<App *>(self);
        if (a->search_bots_) gtk_entry_set_text(GTK_ENTRY(a->search_bots_), "");
        a->refresh();
    }), "ghost"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(fleet_box), srow, FALSE, FALSE, 0);

    fleet_list_ = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(fleet_list_), GTK_SELECTION_SINGLE);
    g_signal_connect(fleet_list_, "row-selected", G_CALLBACK(+[](GtkListBox *, GtkListBoxRow *row, gpointer self) {
        auto *a = static_cast<App *>(self);
        if (!row || a->top_bot_syncing_) return;
        const char *lbl = static_cast<const char *>(g_object_get_data(G_OBJECT(row), "bot_label"));
        if (!lbl || !lbl[0] || a->aktif_ == lbl) return;
        a->aktif_ = lbl;
        a->chat_lines_ = 0;
        std::string err;
        a->post_ok("/api/bot/switch", "{\"label\":\"" + jesc(a->aktif_) + "\"}", &err);
        a->refresh_detail();
    }), this);
    GtkWidget *fscroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(fscroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(fscroll), fleet_list_);
    gtk_box_pack_start(GTK_BOX(fleet_box), fscroll, TRUE, TRUE, 0);

    GtkWidget *fg = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(fg), 6);
    gtk_grid_set_column_spacing(GTK_GRID(fg), 6);
    gtk_grid_set_column_homogeneous(GTK_GRID(fg), TRUE);
    gtk_grid_attach(GTK_GRID(fg), toolbtn("Connect", G_CALLBACK(on_connect), "start"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(fg), toolbtn("Disconnect", G_CALLBACK(on_disconnect), "ghost"), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(fg), toolbtn("Start All", G_CALLBACK(on_connect_semua), "ghost"), 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(fg), toolbtn("Stop All", G_CALLBACK(on_disconnect_semua), "danger"), 1, 1, 1, 1);
    gtk_box_pack_start(GTK_BOX(fleet_box), fg, FALSE, FALSE, 0);

    GtkWidget *b_rm = toolbtn("Remove Bot", G_CALLBACK(on_del_bot), "danger");
    gtk_widget_set_hexpand(b_rm, TRUE);
    gtk_box_pack_start(GTK_BOX(fleet_box), b_rm, FALSE, FALSE, 0);

    gtk_paned_pack1(GTK_PANED(body), fleet_box, FALSE, FALSE);
    gtk_paned_pack2(GTK_PANED(body), detail_page(), TRUE, FALSE);
    return body;
}

GtkWidget *App::tab_list() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(v), "pane");

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Select All", G_CALLBACK(on_pilih_semua), "ghost"), FALSE, FALSE, 0);
    GtkWidget *multi = gtk_check_button_new_with_label("Multi-Select");
    gtk_style_context_add_class(gtk_widget_get_style_context(multi), "dim");
    g_signal_connect(multi, "toggled", G_CALLBACK(on_multi_select), this);
    gtk_box_pack_start(GTK_BOX(bar), multi, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Connect", G_CALLBACK(on_connect), "start"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Disconnect", G_CALLBACK(on_disconnect), "ghost"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Start All", G_CALLBACK(on_connect_semua), "ghost"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Stop All", G_CALLBACK(on_disconnect_semua), "danger"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), bar, FALSE, FALSE, 0);

    store_bots_ = gtk_list_store_new(11, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                                     G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                                     G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                                     G_TYPE_STRING, G_TYPE_BOOLEAN);
    view_bots_ = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store_bots_));
    gtk_tree_view_set_grid_lines(GTK_TREE_VIEW(view_bots_), GTK_TREE_VIEW_GRID_LINES_NONE);
    const char *judul[] = {"BOT", "NAME", "LEVEL", "MALADY", "PING", "STATUS",
                           "PROXY", "WORLD", "POS", "GEMS"};
    const int lebar[] = {110, 130, 52, 130, 58, 110, 170, 120, 70, 62};
    {
        GtkCellRenderer *r = gtk_cell_renderer_toggle_new();
        g_signal_connect(r, "toggled", G_CALLBACK(on_toggle_bot), this);
        GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(
            "SEL", r, "active", 10, nullptr);
        gtk_tree_view_column_set_min_width(c, 50);
        gtk_tree_view_append_column(GTK_TREE_VIEW(view_bots_), c);
    }
    for (int i = 0; i < 10; ++i) add_col(view_bots_, judul[i], i, lebar[i]);
    g_signal_connect(view_bots_, "cursor-changed", G_CALLBACK(on_bot_select), this);

    GtkWidget *scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll), view_bots_);
    gtk_box_pack_start(GTK_BOX(v), scroll, TRUE, TRUE, 0);

    bots_bar_ = gtk_label_new("Online 0   ·   Offline 0   ·   Total 0   ·   Gems 0");
    gtk_widget_set_halign(bots_bar_, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(bots_bar_), "dim");
    gtk_box_pack_start(GTK_BOX(v), bots_bar_, FALSE, FALSE, 0);
    return v;
}

GtkWidget *App::detail_main() {
    GtkWidget *scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroll), FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(scroll), "plain");

    GtkWidget *cols = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    gtk_style_context_add_class(gtk_widget_get_style_context(cols), "pane");
    gtk_box_set_homogeneous(GTK_BOX(cols), TRUE);
    gtk_container_add(GTK_CONTAINER(scroll), cols);

    auto add_kv = [](GtkWidget *grid, int r, const char *k, GtkWidget **out) {
        GtkWidget *lk = gtk_label_new(k);
        gtk_widget_set_halign(lk, GTK_ALIGN_START);
        gtk_style_context_add_class(gtk_widget_get_style_context(lk), "dim");
        GtkWidget *lv = gtk_label_new("—");
        gtk_widget_set_halign(lv, GTK_ALIGN_END);
        gtk_widget_set_hexpand(lv, TRUE);
        gtk_label_set_ellipsize(GTK_LABEL(lv), PANGO_ELLIPSIZE_END);
        gtk_grid_attach(GTK_GRID(grid), lk, 0, r, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), lv, 1, r, 1, 1);
        *out = lv;
    };

    // ---- Left column: Bot Information + Preferences ----
    GtkWidget *col_l = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    GtkWidget *info_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);

    GtkWidget *btn_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(btn_row), toolbtn("Connect", G_CALLBACK(on_connect), "start"), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(btn_row), toolbtn("Disconnect", G_CALLBACK(on_disconnect), "ghost"), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(info_box), btn_row, FALSE, FALSE, 0);

    GtkWidget *kvgrid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(kvgrid), 3);
    gtk_grid_set_column_spacing(GTK_GRID(kvgrid), 12);
    add_kv(kvgrid, 0, "Status", &kv_status_);
    add_kv(kvgrid, 1, "Activity", &kv_activity_);
    add_kv(kvgrid, 2, "User", &kv_user_);
    add_kv(kvgrid, 3, "World", &kv_world_);
    add_kv(kvgrid, 4, "Players here", &kv_players_);
    add_kv(kvgrid, 5, "Ping", &kv_ping_);
    add_kv(kvgrid, 6, "Gems", &kv_gems_);
    add_kv(kvgrid, 7, "Level", &kv_level_);
    add_kv(kvgrid, 8, "Malady", &kv_malady_);
    add_kv(kvgrid, 9, "Online for", &kv_uptime_);
    gtk_box_pack_start(GTK_BOX(info_box), kvgrid, FALSE, FALSE, 2);

    gtk_box_pack_start(GTK_BOX(info_box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 2);

    GtkWidget *wrow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    entry_warp_ = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_warp_), "World name");
    g_signal_connect(entry_warp_, "activate", G_CALLBACK(on_warp), this);
    gtk_box_pack_start(GTK_BOX(wrow), entry_warp_, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(wrow), toolbtn("Join World", G_CALLBACK(on_warp), "primary"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(info_box), wrow, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(col_l), card("Bot Information", info_box), FALSE, FALSE, 0);

    // Preferences card
    GtkWidget *pref_box = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(pref_box), 8);
    gtk_grid_set_column_spacing(GTK_GRID(pref_box), 12);
    GtkWidget *l_ar = gtk_label_new("Auto Reconnect");
    gtk_widget_set_halign(l_ar, GTK_ALIGN_START);
    gtk_widget_set_hexpand(l_ar, TRUE);
    sw_auto_reconnect_ = gtk_switch_new();
    gtk_widget_set_halign(sw_auto_reconnect_, GTK_ALIGN_END);
    gtk_widget_set_valign(sw_auto_reconnect_, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(sw_auto_reconnect_, FALSE);
    gtk_switch_set_active(GTK_SWITCH(sw_auto_reconnect_), FALSE);
    g_signal_connect(sw_auto_reconnect_, "notify::active", G_CALLBACK(+[](GObject *, GParamSpec *, gpointer self) {
        static_cast<App *>(self)->sync_prefs();
    }), this);
    gtk_grid_attach(GTK_GRID(pref_box), l_ar, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(pref_box), sw_auto_reconnect_, 1, 0, 1, 1);

    GtkWidget *l_ard = gtk_label_new("Reconnect Delay (s)");
    gtk_widget_set_halign(l_ard, GTK_ALIGN_START);
    gtk_widget_set_hexpand(l_ard, TRUE);
    spin_reconnect_delay_ = gtk_spin_button_new_with_range(2, 120, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin_reconnect_delay_), 10);
    g_signal_connect(spin_reconnect_delay_, "value-changed", G_CALLBACK(+[](GtkSpinButton *, gpointer self) {
        static_cast<App *>(self)->sync_prefs();
    }), this);
    gtk_grid_attach(GTK_GRID(pref_box), l_ard, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(pref_box), spin_reconnect_delay_, 1, 1, 1, 1);

    gtk_box_pack_start(GTK_BOX(col_l), card("Preferences", pref_box), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(cols), col_l, TRUE, TRUE, 0);

    // ---- Right column: Movement + AutoCollect Settings ----
    GtkWidget *col_r = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    GtkWidget *mov_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);

    GtkWidget *mhdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_pack_start(GTK_BOX(mhdr), toolbtn("Respawn", G_CALLBACK(on_respawn), "ghost"), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(mhdr), toolbtn("Collect", G_CALLBACK(on_collect), "ghost"), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(mhdr), toolbtn("Profile", G_CALLBACK(on_profil), "ghost"), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(mov_box), mhdr, FALSE, FALSE, 0);

    GtkWidget *dpad = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(dpad), 6);
    gtk_grid_set_column_spacing(GTK_GRID(dpad), 6);
    gtk_widget_set_halign(dpad, GTK_ALIGN_CENTER);
    auto dbtn = [&](const char *lbl, const char *dir, int c, int r) {
        GtkWidget *b = gtk_button_new_with_label(lbl);
        gtk_widget_set_size_request(b, 52, 34);
        g_object_set_data_full(G_OBJECT(b), "arah", g_strdup(dir), g_free);
        g_signal_connect(b, "clicked", G_CALLBACK(on_move), this);
        gtk_grid_attach(GTK_GRID(dpad), b, c, r, 1, 1);
    };
    dbtn("↑", "up", 1, 0);
    dbtn("←", "left", 0, 1);
    GtkWidget *b_enter = toolbtn("↵", G_CALLBACK(+[](GtkButton *, gpointer self) {
        auto *a = static_cast<App *>(self);
        if (a->aktif_.empty()) return;
        std::string err;
        a->post_ok("/api/command", "{\"command\":\"enter " + jesc(a->aktif_) + "\"}", &err);
    }), "ghost");
    gtk_widget_set_size_request(b_enter, 52, 34);
    gtk_grid_attach(GTK_GRID(dpad), b_enter, 1, 1, 1, 1);
    dbtn("→", "right", 2, 1);
    dbtn("↓", "down", 1, 2);
    gtk_box_pack_start(GTK_BOX(mov_box), dpad, FALSE, FALSE, 4);

    GtkWidget *srow2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    entry_say_main_ = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_say_main_), "Say...");
    auto send_say = +[](GtkWidget *, gpointer self) {
        auto *a = static_cast<App *>(self);
        if (!a->entry_say_main_ || a->aktif_.empty()) return;
        std::string txt = gtk_entry_get_text(GTK_ENTRY(a->entry_say_main_));
        if (txt.empty()) return;
        std::string err;
        a->post_ok("/api/command", "{\"command\":\"say " + jesc(a->aktif_) + " " + jesc(txt) + "\"}", &err);
        gtk_entry_set_text(GTK_ENTRY(a->entry_say_main_), "");
    };
    g_signal_connect(entry_say_main_, "activate", G_CALLBACK(send_say), this);
    gtk_box_pack_start(GTK_BOX(srow2), entry_say_main_, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(srow2), toolbtn("Send", G_CALLBACK(send_say), "primary"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(mov_box), srow2, FALSE, FALSE, 0);

    entry_owner_growid_ = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_owner_growid_), "Owner GrowID");
    g_signal_connect(entry_owner_growid_, "activate", G_CALLBACK(+[](GtkEntry *, gpointer self) {
        static_cast<App *>(self)->sync_prefs();
    }), this);
    gtk_box_pack_start(GTK_BOX(mov_box), entry_owner_growid_, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(col_r), card("Movement", mov_box), FALSE, FALSE, 0);

    // AutoCollect Settings card
    GtkWidget *ac_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(ac_grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(ac_grid), 12);
    auto add_sw = [&](int r, const char *lbl, GtkWidget **out) {
        GtkWidget *l = gtk_label_new(lbl);
        gtk_widget_set_halign(l, GTK_ALIGN_START);
        gtk_widget_set_hexpand(l, TRUE);
        *out = gtk_switch_new();
        gtk_widget_set_halign(*out, GTK_ALIGN_END);
        gtk_widget_set_valign(*out, GTK_ALIGN_CENTER);
        gtk_widget_set_hexpand(*out, FALSE);
        g_signal_connect(*out, "notify::active", G_CALLBACK(+[](GObject *, GParamSpec *, gpointer self) {
            static_cast<App *>(self)->sync_prefs();
        }), this);
        gtk_grid_attach(GTK_GRID(ac_grid), l, 0, r, 1, 1);
        gtk_grid_attach(GTK_GRID(ac_grid), *out, 1, r, 1, 1);
    };
    add_sw(0, "AutoCollect", &sw_autocollect_);
    add_sw(1, "Ignore Gems", &sw_ignore_gems_);
    add_sw(2, "Ignore Essences", &sw_ignore_essences_);

    GtkWidget *l_rng = gtk_label_new("Range (tiles)");
    gtk_widget_set_halign(l_rng, GTK_ALIGN_START);
    gtk_widget_set_hexpand(l_rng, TRUE);
    spin_collect_range_ = gtk_spin_button_new_with_range(1, 15, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin_collect_range_), 3);
    g_signal_connect(spin_collect_range_, "value-changed", G_CALLBACK(+[](GtkSpinButton *, gpointer self) {
        static_cast<App *>(self)->sync_prefs();
    }), this);
    gtk_grid_attach(GTK_GRID(ac_grid), l_rng, 0, 3, 1, 1);
    gtk_grid_attach(GTK_GRID(ac_grid), spin_collect_range_, 1, 3, 1, 1);

    gtk_box_pack_start(GTK_BOX(col_r), card("AutoCollect Settings", ac_grid), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(cols), col_r, TRUE, TRUE, 0);
    return scroll;
}

GtkWidget *App::detail_page() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkStyleContext *pc = gtk_widget_get_style_context(v);
    gtk_style_context_add_class(pc, "pane");

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    detail_judul_ = gtk_label_new("—");
    gtk_widget_set_name(detail_judul_, "botjudul");
    gtk_box_pack_start(GTK_BOX(bar), detail_judul_, FALSE, FALSE, 4);

    GtkWidget *sp = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(sp, TRUE);
    gtk_box_pack_start(GTK_BOX(bar), sp, TRUE, TRUE, 0);

    detail_sub_ = gtk_label_new("");
    GtkStyleContext *sc = gtk_widget_get_style_context(detail_sub_);
    gtk_style_context_add_class(sc, "dim");
    gtk_box_pack_start(GTK_BOX(bar), detail_sub_, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(v), bar, FALSE, FALSE, 0);

    detail_notebook_ = gtk_notebook_new();
    gtk_notebook_set_show_border(GTK_NOTEBOOK(detail_notebook_), FALSE);
    gtk_box_pack_start(GTK_BOX(v), detail_notebook_, TRUE, TRUE, 8);

    gtk_notebook_append_page(GTK_NOTEBOOK(detail_notebook_), detail_main(), gtk_label_new("Main"));
    gtk_notebook_append_page(GTK_NOTEBOOK(detail_notebook_), detail_fitur(), gtk_label_new("Automation"));
    gtk_notebook_append_page(GTK_NOTEBOOK(detail_notebook_), detail_map(), gtk_label_new("World"));
    gtk_notebook_append_page(GTK_NOTEBOOK(detail_notebook_), detail_console(), gtk_label_new("Console"));
    gtk_notebook_append_page(GTK_NOTEBOOK(detail_notebook_), detail_chat(), gtk_label_new("Chat"));
    gtk_notebook_append_page(GTK_NOTEBOOK(detail_notebook_), detail_inv(), gtk_label_new("Inventory"));
    gtk_notebook_append_page(GTK_NOTEBOOK(detail_notebook_), detail_paket(), gtk_label_new("Packets"));
    return v;
}

// ------------------------------------ detail: tab Mod Menu (kiri/kanan) ---
// Kiri = daftar fitur (sidebar). Kanan = halaman pengaturan fitur terpilih.
// Halaman dibangun dari skema server, jadi tiap fitur punya form lengkap
// sendiri, bukan cuma saklar on/off.
GtkWidget *App::detail_fitur() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkStyleContext *pc = gtk_widget_get_style_context(v);
    gtk_style_context_add_class(pc, "pane");

    GtkWidget *paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_paned_set_position(GTK_PANED(paned), 208);
    gtk_box_pack_start(GTK_BOX(v), paned, TRUE, TRUE, 0);

    // ---- sidebar ----
    GtkWidget *kiri = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    GtkStyleContext *kc = gtk_widget_get_style_context(kiri);
    gtk_style_context_add_class(kc, "card");
    gtk_widget_set_size_request(kiri, 200, -1);

    GtkWidget *judul = gtk_label_new("MOD MENU");
    gtk_widget_set_halign(judul, GTK_ALIGN_START);
    GtkStyleContext *jc = gtk_widget_get_style_context(judul);
    gtk_style_context_add_class(jc, "cardtitle");
    gtk_box_pack_start(GTK_BOX(kiri), judul, FALSE, FALSE, 0);

    GtkWidget *scl = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scl),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    GtkStyleContext *sc_c = gtk_widget_get_style_context(scl);
    gtk_style_context_add_class(sc_c, "plain");
    detail_list_ = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(detail_list_), GTK_SELECTION_SINGLE);
    g_signal_connect(detail_list_, "row-selected", G_CALLBACK(on_detail_row), this);
    gtk_container_add(GTK_CONTAINER(scl), detail_list_);
    gtk_box_pack_start(GTK_BOX(kiri), scl, TRUE, TRUE, 0);
    gtk_paned_pack1(GTK_PANED(paned), kiri, FALSE, FALSE);

    // ---- kanan: halaman per fitur ----
    detail_stack_ = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(detail_stack_),
                                  GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(detail_stack_), 120);
    GtkWidget *kosong = gtk_label_new("Pilih fitur di kiri");
    GtkStyleContext *ec = gtk_widget_get_style_context(kosong);
    gtk_style_context_add_class(ec, "empty-title");
    gtk_stack_add_named(GTK_STACK(detail_stack_), kosong, "kosong");
    gtk_stack_set_visible_child_name(GTK_STACK(detail_stack_), "kosong");
    GtkWidget *kanan = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_start(kanan, 10);
    gtk_box_pack_start(GTK_BOX(kanan), detail_stack_, TRUE, TRUE, 0);
    gtk_paned_pack2(GTK_PANED(paned), kanan, TRUE, FALSE);
    return v;
}

// ------------------------------------------------------------ tabel tile ---
// ------------------------------------------------ detail: tab Chat ---
GtkWidget *App::detail_chat() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(v), "pane");

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *ct = gtk_label_new("WORLD CHAT");
    gtk_style_context_add_class(gtk_widget_get_style_context(ct), "cardtitle");
    gtk_widget_set_halign(ct, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(top), ct, TRUE, TRUE, 0);
    GtkWidget *las = gtk_label_new("Auto-scroll");
    gtk_style_context_add_class(gtk_widget_get_style_context(las), "dim");
    sw_chat_autoscroll_ = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(sw_chat_autoscroll_), TRUE);
    gtk_box_pack_start(GTK_BOX(top), las, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(top), sw_chat_autoscroll_, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(top), toolbtn("Clear", G_CALLBACK(+[](GtkButton *, gpointer self) {
        auto *a = static_cast<App *>(self);
        if (a->view_chat_) gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(a->view_chat_)), "", 0);
        a->chat_lines_ = 0;
    }), "ghost"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), top, FALSE, FALSE, 0);

    view_chat_ = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(view_chat_), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view_chat_), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view_chat_), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view_chat_), 12);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view_chat_), 10);
    GtkWidget *sc = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(sc), view_chat_);
    gtk_box_pack_start(GTK_BOX(v), sc, TRUE, TRUE, 0);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    entry_chat_ = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_chat_), "Say to world...");
    g_signal_connect(entry_chat_, "activate", G_CALLBACK(on_chat_enter), this);
    gtk_box_pack_start(GTK_BOX(bar), entry_chat_, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Send", G_CALLBACK(on_send_chat), "primary"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), bar, FALSE, FALSE, 0);
    return v;
}

// --------------------------------------------- detail: tab Console ---
GtkWidget *App::detail_console() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkStyleContext *pc = gtk_widget_get_style_context(v);
    gtk_style_context_add_class(pc, "pane");

    view_console_ = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(view_console_), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view_console_), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view_console_), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view_console_), 10);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view_console_), 8);
    GtkWidget *sc = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(sc), view_console_);
    gtk_box_pack_start(GTK_BOX(v), sc, TRUE, TRUE, 0);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    entry_cmd_ = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_cmd_),
                                   "say halo  ·  warp WORLD  ·  run skrip.lua");
    g_signal_connect(entry_cmd_, "activate", G_CALLBACK(on_cmd_enter), this);
    gtk_box_pack_start(GTK_BOX(bar), entry_cmd_, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Kirim", G_CALLBACK(on_send_cmd), "primary"),
                       FALSE, FALSE, 0);
    gtk_widget_set_margin_top(bar, 8);
    gtk_box_pack_start(GTK_BOX(v), bar, FALSE, FALSE, 0);
    return v;
}

// ---------------------------------------------- detail: tab Dunia ---
// Peta digambar dari sprite asli `tiles_pageN.rttex` (lewat /api/sprite),
// jadi tiap koordinat tampil sebagai gambar bloknya sendiri.
GtkWidget *App::detail_map() {
    GtkWidget *paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_paned_set_position(GTK_PANED(paned), 680);

    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(v), "pane");
    GtkWidget *bingkai = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(bingkai), "mapbingkai");
    peta_area_ = gtk_drawing_area_new();
    gtk_widget_set_hexpand(peta_area_, TRUE);
    gtk_widget_set_vexpand(peta_area_, TRUE);
    g_signal_connect(peta_area_, "draw", G_CALLBACK(on_map_draw), this);
    gtk_widget_add_events(peta_area_, GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_BUTTON_PRESS_MASK);
    g_signal_connect(peta_area_, "motion-notify-event", G_CALLBACK(on_map_motion), this);
    g_signal_connect(peta_area_, "button-press-event", G_CALLBACK(+[](GtkWidget *, GdkEventButton *ev, gpointer self) -> gboolean {
        auto *a = static_cast<App *>(self);
        if (ev->button != 1 || a->aktif_.empty() || a->peta_w_ <= 0 || a->peta_h_ <= 0) return FALSE;
        double S = a->peta_S_ > 0 ? a->peta_S_ : 32;
        int tx = static_cast<int>((ev->x - a->peta_offx_) / S);
        int ty = static_cast<int>((ev->y - a->peta_offy_) / S);
        if (tx < 0 || ty < 0 || tx >= a->peta_w_ || ty >= a->peta_h_) return FALSE;
        if (a->map_note_) {
            char buf[96];
            std::snprintf(buf, sizeof buf, "Walking to (%d, %d)...", tx, ty);
            gtk_label_set_text(GTK_LABEL(a->map_note_), buf);
        }
        std::string base = a->http_.base();
        std::string lbl = a->aktif_;
        std::thread([base, lbl, tx, ty]() {
            Http h(base);
            char body[256];
            std::snprintf(body, sizeof body,
                          "{\"label\":\"%s\",\"feature\":\"pathfinder\",\"action\":\"start\",\"options\":{\"x\":%d,\"y\":%d}}",
                          jesc(lbl).c_str(), tx, ty);
            h.post("/api/feature", body);
        }).detach();
        return TRUE;
    }), this);
    gtk_box_pack_start(GTK_BOX(bingkai), peta_area_, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(v), bingkai, TRUE, TRUE, 0);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    map_note_ = gtk_label_new("Offline — connect bot to load world");
    gtk_widget_set_halign(map_note_, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(map_note_), "dim");
    gtk_box_pack_start(GTK_BOX(bar), map_note_, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Refresh Map", G_CALLBACK(on_refresh), "ghost"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), bar, FALSE, FALSE, 0);
    gtk_paned_pack1(GTK_PANED(paned), v, TRUE, FALSE);

    // GrowScan panel on right
    GtkWidget *gs_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(gs_box), "pane");
    gtk_widget_set_size_request(gs_box, 240, -1);

    gs_summary_ = gtk_label_new("Tiles: 0 · Seeds: 0 · Drops: 0 · Gems: 0");
    gtk_widget_set_halign(gs_summary_, GTK_ALIGN_START);
    gtk_label_set_line_wrap(GTK_LABEL(gs_summary_), TRUE);
    gtk_box_pack_start(GTK_BOX(gs_box), gs_summary_, FALSE, FALSE, 0);

    GtkWidget *gs_opt = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *l_og = gtk_label_new("Only Gems");
    gtk_style_context_add_class(gtk_widget_get_style_context(l_og), "dim");
    sw_gs_only_gems_ = gtk_switch_new();
    g_signal_connect(sw_gs_only_gems_, "notify::active", G_CALLBACK(+[](GObject *, GParamSpec *, gpointer self) {
        static_cast<App *>(self)->refresh_growscan();
    }), this);
    gtk_box_pack_start(GTK_BOX(gs_opt), l_og, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(gs_opt), sw_gs_only_gems_, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(gs_opt), toolbtn("Scan", G_CALLBACK(+[](GtkButton *, gpointer self) {
        static_cast<App *>(self)->refresh_growscan();
    }), "primary"), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(gs_box), gs_opt, FALSE, FALSE, 0);

    gs_list_ = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(gs_list_), GTK_SELECTION_NONE);
    GtkWidget *gsc = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(gsc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(gsc), gs_list_);
    gtk_box_pack_start(GTK_BOX(gs_box), gsc, TRUE, TRUE, 0);

    gtk_paned_pack2(GTK_PANED(paned), card("GrowScan", gs_box), FALSE, FALSE);
    return paned;
}

// ------------------------------------------ detail: tab Inventaris ---
GtkWidget *App::detail_inv() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkStyleContext *pc = gtk_widget_get_style_context(v);
    gtk_style_context_add_class(pc, "pane");

    GtkWidget *scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_style_context_add_class(gtk_widget_get_style_context(scroll), "plain");

    // Tiap item = satu kotak tile 64 px: gambar item + jumlah di sudut.
    inv_flow_ = gtk_flow_box_new();
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(inv_flow_), GTK_SELECTION_NONE);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(inv_flow_), 40);
    gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(inv_flow_), 1);
    gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(inv_flow_), 8);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(inv_flow_), 8);
    gtk_widget_set_margin_start(inv_flow_, 12);
    gtk_widget_set_margin_end(inv_flow_, 12);
    gtk_widget_set_margin_top(inv_flow_, 12);
    gtk_widget_set_halign(inv_flow_, GTK_ALIGN_FILL);
    gtk_widget_set_valign(inv_flow_, GTK_ALIGN_START);
    gtk_widget_set_hexpand(inv_flow_, TRUE);
    gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(inv_flow_), TRUE);
    gtk_container_add(GTK_CONTAINER(scroll), inv_flow_);
    gtk_box_pack_start(GTK_BOX(v), scroll, TRUE, TRUE, 0);

    inv_note_ = gtk_label_new("—");
    gtk_widget_set_halign(inv_note_, GTK_ALIGN_START);
    GtkStyleContext *nc = gtk_widget_get_style_context(inv_note_);
    gtk_style_context_add_class(nc, "dim");
    gtk_widget_set_margin_top(inv_note_, 8);
    gtk_widget_set_margin_start(inv_note_, 12);
    gtk_box_pack_start(GTK_BOX(v), inv_note_, FALSE, FALSE, 0);
    return v;
}

// ------------------------------------------------ detail: tab Info ---
GtkWidget *App::detail_info() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkStyleContext *pc = gtk_widget_get_style_context(v);
    gtk_style_context_add_class(pc, "pane");

    detail_info_ = gtk_label_new("—");
    gtk_label_set_xalign(GTK_LABEL(detail_info_), 0.0);
    gtk_label_set_yalign(GTK_LABEL(detail_info_), 0.0);
    gtk_label_set_selectable(GTK_LABEL(detail_info_), TRUE);
    gtk_label_set_line_wrap(GTK_LABEL(detail_info_), TRUE);
    GtkStyleContext *c = gtk_widget_get_style_context(detail_info_);
    gtk_style_context_add_class(c, "mono");
    // Harus di dalam scrolled window: GtkNotebook memakai min-height
    // TERBESAR dari semua halaman, dan label panjang tanpa scroll membuat
    // window dipaksa lebih tinggi dari layar (isi bawah terpotong).
    GtkWidget *sc = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(sc), detail_info_);
    gtk_box_pack_start(GTK_BOX(v), sc, TRUE, TRUE, 0);
    return v;
}

// ------------------------------------------------ detail: tab Paket ---
// Jurnal paket masuk/keluar. Untuk debugging: drop item di badan bot lalu
// lihat paket type 14 (ItemChangeObject) yang dikirim server.
GtkWidget *App::detail_paket() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkStyleContext *pc = gtk_widget_get_style_context(v);
    gtk_style_context_add_class(pc, "pane");

    view_paket_ = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(view_paket_), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view_paket_), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view_paket_), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view_paket_), 10);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view_paket_), 8);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(view_paket_), TRUE);
    GtkWidget *sc = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(sc), view_paket_);
    gtk_box_pack_start(GTK_BOX(v), sc, TRUE, TRUE, 0);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_margin_top(bar, 8);
    gtk_widget_set_margin_start(bar, 10);
    gtk_box_pack_start(GTK_BOX(bar),
                       toolbtn("Segarkan", G_CALLBACK(on_refresh), "ghost"),
                       FALSE, FALSE, 0);
    GtkWidget *note = gtk_label_new(
        "in = dari server, out = dari bot. type 14 = ItemChangeObject (item jatuh).");
    GtkStyleContext *nc = gtk_widget_get_style_context(note);
    gtk_style_context_add_class(nc, "dim");
    gtk_box_pack_start(GTK_BOX(bar), note, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), bar, FALSE, FALSE, 0);
    return v;
}

// ------------------------------------------------------------ Console ---
GtkWidget *App::tab_executor() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkStyleContext *pc = gtk_widget_get_style_context(v);
    gtk_style_context_add_class(pc, "pane");

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    entry_script_name_ = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_script_name_), "nama_skrip.lua");
    gtk_widget_set_size_request(entry_script_name_, 230, -1);
    gtk_box_pack_start(GTK_BOX(bar), entry_script_name_, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Baru", G_CALLBACK(on_new_script), "ghost"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Simpan", G_CALLBACK(on_save_script), "ghost"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Jalankan", G_CALLBACK(on_run_script), "primary"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Stop", G_CALLBACK(on_stop_script), "ghost"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Hapus", G_CALLBACK(on_del_script), "danger"), FALSE, FALSE, 0);

    GtkWidget *sp = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(sp, TRUE);
    gtk_box_pack_start(GTK_BOX(bar), sp, TRUE, TRUE, 0);
    exec_note_ = gtk_label_new("—");
    GtkStyleContext *nc = gtk_widget_get_style_context(exec_note_);
    gtk_style_context_add_class(nc, "dim");
    gtk_box_pack_start(GTK_BOX(bar), exec_note_, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), bar, FALSE, FALSE, 0);

    GtkWidget *paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_paned_set_position(GTK_PANED(paned), 260);
    gtk_box_pack_start(GTK_BOX(v), paned, TRUE, TRUE, 12);

    store_scripts_ = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_STRING);
    view_scripts_ = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store_scripts_));
    add_col(view_scripts_, "SKRIP", 0, 150);
    add_col(view_scripts_, "BARIS", 1, 50);
    g_signal_connect(view_scripts_, "cursor-changed", G_CALLBACK(on_script_row), this);
    GtkWidget *sc1 = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(sc1), view_scripts_);
    gtk_paned_pack1(GTK_PANED(paned), sc1, TRUE, FALSE);

    editor_ = gtk_text_view_new();
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(editor_), TRUE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(editor_), 10);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(editor_), 8);
    GtkWidget *sc2 = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(sc2), editor_);
    gtk_paned_pack2(GTK_PANED(paned), sc2, TRUE, FALSE);
    return v;
}

// -------------------------------------------------------------- Proxy ---
GtkWidget *App::tab_proxy() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkStyleContext *pc = gtk_widget_get_style_context(v);
    gtk_style_context_add_class(pc, "pane");

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("+ Tambah Proxy", G_CALLBACK(on_add_proxy), "primary"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Uji semua", G_CALLBACK(on_check_proxy), "ghost"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Hapus", G_CALLBACK(on_del_proxy), "danger"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Buang yang mati", G_CALLBACK(on_purge_proxy), "ghost"), FALSE, FALSE, 0);

    GtkWidget *sp = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(sp, TRUE);
    gtk_box_pack_start(GTK_BOX(bar), sp, TRUE, TRUE, 0);

    GtkWidget *lbl = gtk_label_new("Pakai untuk");
    GtkStyleContext *lc = gtk_widget_get_style_context(lbl);
    gtk_style_context_add_class(lc, "dim");
    gtk_box_pack_start(GTK_BOX(bar), lbl, FALSE, FALSE, 0);
    combo_proxy_bot_ = gtk_combo_box_text_new();
    gtk_widget_set_size_request(combo_proxy_bot_, 150, -1);
    gtk_box_pack_start(GTK_BOX(bar), combo_proxy_bot_, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), toolbtn("Pasang", G_CALLBACK(on_use_proxy), "ghost"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), bar, FALSE, FALSE, 0);

    store_proxies_ = gtk_list_store_new(5, G_TYPE_STRING, G_TYPE_STRING,
                                        G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    view_proxies_ = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store_proxies_));
    const char *judul[] = {"HOST", "PORT", "USER", "STATUS", "LATENSI"};
    const int lebar[] = {220, 80, 140, 190, 90};
    for (int i = 0; i < 5; ++i) add_col(view_proxies_, judul[i], i, lebar[i]);

    GtkWidget *scroll = gtk_scrolled_window_new(nullptr, nullptr);
    GtkWidget *overlay = gtk_overlay_new();
    gtk_container_add(GTK_CONTAINER(scroll), view_proxies_);
    gtk_container_add(GTK_CONTAINER(overlay), scroll);

    // empty state: tampil saat daftar kosong
    GtkWidget *kosong = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_valign(kosong, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(kosong, GTK_ALIGN_CENTER);
    GtkWidget *kt = gtk_label_new("Belum ada proxy");
    GtkWidget *ks = gtk_label_new("klik “+ Tambah Proxy”, satu entri per baris");
    GtkStyleContext *k1 = gtk_widget_get_style_context(kt);
    GtkStyleContext *k2 = gtk_widget_get_style_context(ks);
    gtk_style_context_add_class(k1, "empty-title");
    gtk_style_context_add_class(k2, "dim");
    gtk_box_pack_start(GTK_BOX(kosong), kt, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(kosong), ks, FALSE, FALSE, 0);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), kosong);
    proxy_kosong_ = kosong;

    gtk_box_pack_start(GTK_BOX(v), overlay, TRUE, TRUE, 12);

    proxy_note_ = gtk_label_new("Total proxy: 0   ·   0 hidup");
    gtk_widget_set_halign(proxy_note_, GTK_ALIGN_START);
    GtkStyleContext *nc = gtk_widget_get_style_context(proxy_note_);
    gtk_style_context_add_class(nc, "dim");
    gtk_box_pack_start(GTK_BOX(v), proxy_note_, FALSE, FALSE, 0);
    return v;
}

// ------------------------------------------------------------- Switch ---
GtkWidget *App::tab_database() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkStyleContext *pc = gtk_widget_get_style_context(v);
    gtk_style_context_add_class(pc, "pane");

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *cari = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(cari), "Cari item (nama atau ID)…");
    gtk_widget_set_size_request(cari, 300, -1);
    g_signal_connect(cari, "search-changed", G_CALLBACK(on_item_search), this);
    gtk_box_pack_start(GTK_BOX(bar), cari, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), bar, FALSE, FALSE, 0);

    // Kolom 0 = pixbuf sprite item, supaya daftar kelihatan seperti database
    // deltaX (gambar + nama), bukan tabel teks kosong.
    store_items_ = gtk_list_store_new(6, GDK_TYPE_PIXBUF, G_TYPE_STRING,
                                      G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                                      G_TYPE_STRING);
    view_items_ = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store_items_));
    gtk_tree_view_set_grid_lines(GTK_TREE_VIEW(view_items_), GTK_TREE_VIEW_GRID_LINES_NONE);
    {
        GtkCellRenderer *r = gtk_cell_renderer_pixbuf_new();
        g_object_set(r, "xpad", 6, "ypad", 3, nullptr);
        GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(
            "", r, "pixbuf", 0, nullptr);
        gtk_tree_view_column_set_min_width(c, 46);
        gtk_tree_view_append_column(GTK_TREE_VIEW(view_items_), c);
    }
    const char *judul[] = {"ID", "NAMA", "RARITY", "TIPE", "GROW"};
    const int lebar[] = {80, 300, 80, 80, 90};
    for (int i = 0; i < 5; ++i) add_col(view_items_, judul[i], i + 1, lebar[i]);
    GtkWidget *scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(scroll), view_items_);
    gtk_box_pack_start(GTK_BOX(v), scroll, TRUE, TRUE, 12);

    items_note_ = gtk_label_new("—");
    gtk_widget_set_halign(items_note_, GTK_ALIGN_START);
    GtkStyleContext *nc = gtk_widget_get_style_context(items_note_);
    gtk_style_context_add_class(nc, "dim");
    gtk_box_pack_start(GTK_BOX(v), items_note_, FALSE, FALSE, 0);
    return v;
}

// ----------------------------------------------------------- Settings ---
// -------------------------------------------------------------- Tools ---
GtkWidget *App::tab_tools() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(v), "pane");

    GtkWidget *pbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    GtkWidget *prow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    entry_preset_name_ = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_preset_name_), "Preset name (e.g. farm_dirt)");
    gtk_box_pack_start(GTK_BOX(prow), entry_preset_name_, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(prow), toolbtn("Save Preset", G_CALLBACK(+[](GtkButton *, gpointer self) {
        auto *a = static_cast<App *>(self);
        if (!a->entry_preset_name_) return;
        std::string nm = gtk_entry_get_text(GTK_ENTRY(a->entry_preset_name_));
        if (nm.empty()) return;
        std::string err;
        a->post_ok("/api/presets", "{\"action\":\"save\",\"name\":\"" + jesc(nm) + "\",\"label\":\"" + jesc(a->aktif_) + "\"}", &err);
        gtk_entry_set_text(GTK_ENTRY(a->entry_preset_name_), "");
        a->refresh_presets();
    }), "primary"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pbox), prow, FALSE, FALSE, 0);

    preset_list_ = gtk_list_box_new();
    GtkWidget *psc = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_widget_set_size_request(psc, -1, 180);
    gtk_container_add(GTK_CONTAINER(psc), preset_list_);
    gtk_box_pack_start(GTK_BOX(pbox), psc, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(v), card("Preset Library", pbox), FALSE, FALSE, 0);

    GtkWidget *ubox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(ubox), toolbtn("Token from HP", G_CALLBACK(on_token_hp), "ghost"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(ubox), toolbtn("Start All Bots", G_CALLBACK(on_connect_semua), "start"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(ubox), toolbtn("Stop All Bots", G_CALLBACK(on_disconnect_semua), "danger"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), card("Quick Utilities", ubox), FALSE, FALSE, 0);
    return v;
}

GtkWidget *App::tab_settings() {
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    GtkStyleContext *pc = gtk_widget_get_style_context(v);
    gtk_style_context_add_class(pc, "pane");

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 24);

    auto baris = [&grid](int r, const char *k, const char *awal, GtkWidget **simpan) {
        GtkWidget *lk = gtk_label_new(k);
        gtk_widget_set_halign(lk, GTK_ALIGN_START);
        GtkStyleContext *c = gtk_widget_get_style_context(lk);
        gtk_style_context_add_class(c, "dim");
        GtkWidget *lv = gtk_label_new(awal);
        gtk_widget_set_halign(lv, GTK_ALIGN_START);
        gtk_grid_attach(GTK_GRID(grid), lk, 0, r, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), lv, 1, r, 1, 1);
        *simpan = lv;
    };
    baris(0, "Uptime", "—", &set_uptime_);
    baris(1, "Item dimuat", "—", &set_items_);
    baris(2, "Skrip", "—", &set_scripts_);
    baris(3, "Akun", "—", &set_accounts_);
    baris(4, "Server lokal", "—", &set_url_);
    baris(5, "Versi", "Lucifer Linux 2.88", &set_versi_);
    baris(6, "Protokol", "225 · GT 5.58", &set_proto_);
    baris(7, "Folder data", "data/", &set_data_dir_);
    gtk_box_pack_start(GTK_BOX(v), card("Status backend", grid), FALSE, FALSE, 0);

    GtkWidget *aksi = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_pack_start(GTK_BOX(aksi), toolbtn("Muat ulang data", G_CALLBACK(on_refresh), "primary"), FALSE, FALSE, 0);
    GtkWidget *ket = gtk_label_new("item, skrip, dan status ditarik ulang dari backend");
    gtk_widget_set_halign(ket, GTK_ALIGN_START);
    GtkStyleContext *kc = gtk_widget_get_style_context(ket);
    gtk_style_context_add_class(kc, "dim");
    gtk_box_pack_start(GTK_BOX(aksi), ket, FALSE, FALSE, 6);
    gtk_box_pack_start(GTK_BOX(v), card("Aksi", aksi), FALSE, FALSE, 0);
    return v;
}

// ----------------------------------------------------------------- UI ---
void App::build_ui() {
    apply_css();
    window_ = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window_), "Lucifer Linux");
    // Ukuran awal = workarea monitor. `gtk_window_maximize` saja tidak cukup:
    // di beberapa WM/Wayland window tetap dipetakan seukuran default_size
    // (di layar 1366x768 tampak "cuma setengah layar").
    {
        int w = 1180, h = 720;
        GdkDisplay *d = gdk_display_get_default();
        GdkMonitor *mon = d ? gdk_display_get_primary_monitor(d) : nullptr;
        if (!mon && d) mon = gdk_display_get_monitor(d, 0);
        if (mon) {
            GdkRectangle wa{};
            gdk_monitor_get_workarea(mon, &wa);
            // Headerbar + dekorasi WM tidak termasuk workarea, jadi kurangi
            // sedikit supaya window tidak menjorok keluar layar.
            if (wa.width > 200) w = wa.width - 8;
            if (wa.height > 200) h = wa.height - 8;
        }
        gtk_window_set_default_size(GTK_WINDOW(window_), w, h);
    }
    // Ikon dock/taskbar (WM_CLASS diset lewat g_set_prgname di main).
    {
        const char *home = g_getenv("HOME");
        std::string ic = repo_ + "/deploy/icons/lucifer.png";
        if (access(ic.c_str(), R_OK) != 0 && home)
            ic = std::string(home) + "/.local/share/icons/hicolor/256x256/apps/lucifer.png";
        if (access(ic.c_str(), R_OK) == 0)
            gtk_window_set_icon_from_file(GTK_WINDOW(window_), ic.c_str(), nullptr);
    }
    g_signal_connect(window_, "destroy", G_CALLBACK(on_destroy), this);

    // ---- Clean Top Bar: brand + global status + window controls ----
    GtkWidget *root_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *topbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_start(topbar, 12);
    gtk_widget_set_margin_end(topbar, 12);
    gtk_widget_set_margin_top(topbar, 6);
    gtk_widget_set_margin_bottom(topbar, 6);

    GtkWidget *brand = gtk_label_new("LUCIFER LINUX");
    gtk_widget_set_name(brand, "brand");
    gtk_box_pack_start(GTK_BOX(topbar), brand, FALSE, FALSE, 4);

    header_status_ = gtk_label_new("●  offline");
    gtk_widget_set_name(header_status_, "statuspill");
    gtk_box_pack_start(GTK_BOX(topbar), header_status_, FALSE, FALSE, 4);

    GtkWidget *tb_sp = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(tb_sp, TRUE);
    gtk_box_pack_start(GTK_BOX(topbar), tb_sp, TRUE, TRUE, 0);

    GtkWidget *b_min = gtk_button_new_from_icon_name("window-minimize-symbolic", GTK_ICON_SIZE_BUTTON);
    GtkWidget *b_close = gtk_button_new_from_icon_name("window-close-symbolic", GTK_ICON_SIZE_BUTTON);
    gtk_style_context_add_class(gtk_widget_get_style_context(b_min), "ghost");
    gtk_style_context_add_class(gtk_widget_get_style_context(b_close), "danger");
    g_signal_connect(b_min, "clicked", G_CALLBACK(on_minimize), this);
    g_signal_connect(b_close, "clicked", G_CALLBACK(on_quit), this);
    gtk_box_pack_start(GTK_BOX(topbar), b_min, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(topbar), b_close, FALSE, FALSE, 0);

    notebook_ = gtk_notebook_new();
    gtk_notebook_set_show_border(GTK_NOTEBOOK(notebook_), FALSE);
    gtk_box_pack_start(GTK_BOX(root_box), topbar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root_box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root_box), notebook_, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(window_), root_box);

    gtk_notebook_append_page(GTK_NOTEBOOK(notebook_), tab_bots(), gtk_label_new("Bots"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook_), tab_list(), gtk_label_new("List"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook_), tab_executor(), gtk_label_new("Executor"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook_), tab_proxy(), gtk_label_new("Proxy"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook_), tab_database(), gtk_label_new("Database"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook_), tab_tools(), gtk_label_new("Tools"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook_), tab_settings(), gtk_label_new("Settings"));
    gtk_widget_show_all(window_);
    // Layar penuh sejak awal: maximize (bukan fullscreen) supaya titlebar
    // dan tombol window tetap ada. Di Wayland beberapa WM mengabaikan
    // maximize sebelum window dipetakan, jadi diulang lewat idle.
    gtk_window_maximize(GTK_WINDOW(window_));
    g_idle_add([](gpointer w) -> gboolean {
        gtk_window_maximize(GTK_WINDOW(w));
        return G_SOURCE_REMOVE;
    }, window_);
    gtk_notebook_set_current_page(GTK_NOTEBOOK(notebook_), tab_awal_);
}

void App::start_backend() {
    // Sudah ada server di port ini? Jangan nyalakan kedua (bind error).
    if (http_.get("/health").ok()) return;
    std::string py = repo_ + "/.venv/bin/python";
    if (access(py.c_str(), X_OK) != 0) py = "python3";
    std::vector<std::string> argv = {
        // `--no-connect` WAJIB: tanpa ini backend langsung connect sendiri
        // setiap GUI dibuka. Kalau GUI dibuka beberapa kali (atau backend
        // masih hidup), akun connect berulang -> ercon/shadowban.
        // Connect harus dari tombol Connect, bukan efek samping membuka GUI.
        py, "-m", "lucifer.cli", "web", "--port", std::to_string(port_),
        "--no-connect"};
    std::vector<char *> cargv;
    for (auto &a : argv) cargv.push_back(const_cast<char *>(a.c_str()));
    cargv.push_back(nullptr);

    GError *err = nullptr;
    gchar **envp = g_get_environ();
    gboolean ok = g_spawn_async(
        repo_.c_str(), cargv.data(), envp,
        static_cast<GSpawnFlags>(G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD),
        nullptr, nullptr, &child_pid_, &err);
    g_strfreev(envp);
    if (!ok) {
        if (err) g_error_free(err);
        child_pid_ = 0;
    }
}

int App::run(int argc, char **argv) {
    gtk_init(&argc, &argv);
    build_ui();
    if (spawn_) start_backend();
    g_timeout_add(600, &App::bootstrap, this);
    g_timeout_add(1500, &App::on_tick, this);
    gtk_main();
    if (child_pid_ > 0) ::kill(child_pid_, SIGTERM);
    return 0;
}

}  // namespace lucifer

// ---------------------------------------------------------------- main ---
// Folder repo ditebak dari lokasi binary: <repo>/desktop/build/lucifer-desktop
// atau <repo>/bin/lucifer-desktop, supaya .desktop bisa jalan dari mana saja.
static std::string tebak_repo() {
    char exe[4096];
    ssize_t n = ::readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n <= 0) return ".";
    exe[n] = 0;
    std::string dir(exe);
    // Cari ke atas sampai 6 tingkat: binary hasil `pasang-desktop.sh` ada di
    // ~/.local/bin, jadi repo tidak akan ketemu kalau hanya naik 3 tingkat.
    for (int naik = 0; naik < 6; ++naik) {
        size_t slash = dir.find_last_of('/');
        if (slash == std::string::npos) break;
        dir.erase(slash);
        if (access((dir + "/lucifer/__init__.py").c_str(), R_OK) == 0) return dir;
    }
    // Fallback: lokasi lazim repo, supaya backend tetap menemukan data/.
    const char *home = g_getenv("HOME");
    if (home) {
        std::string c = std::string(home) + "/Documents/lucifer-linux";
        if (access((c + "/lucifer/__init__.py").c_str(), R_OK) == 0) return c;
    }
    return ".";
}

int main(int argc, char **argv) {
    // WM_CLASS = "lucifer-desktop" — dipakai StartupWMClass di lucifer.desktop
    // supaya ikon dock menempel ke launcher, bukan ikon generik.
    g_set_prgname("lucifer-desktop");
    g_set_application_name("Lucifer Linux");
    gdk_set_program_class("LuciferLinux");
    std::string url = "http://127.0.0.1:8787";
    int port = 8787;
    bool spawn = true;
    std::string repo = tebak_repo();

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--url" && i + 1 < argc) {
            url = argv[++i];
            spawn = false;
        } else if (a == "--port" && i + 1 < argc) {
            port = std::atoi(argv[++i]);
            url = "http://127.0.0.1:" + std::to_string(port);
        } else if (a == "--repo" && i + 1 < argc) {
            repo = argv[++i];
        } else if (a == "--no-spawn") {
            spawn = false;
        } else if (a == "-h" || a == "--help") {
            std::printf(
                "lucifer-desktop — GUI native Lucifer Linux\n"
                "  --repo DIR    folder repo (cari .venv & modul lucifer)\n"
                "  --port N      port dashboard lokal (default 8787)\n"
                "  --url URL     pakai server yang sudah jalan (tanpa spawn)\n"
                "  --no-spawn    jangan nyalakan backend\n");
            return 0;
        }
    }
    lucifer::App app(url, spawn, repo, port);
    if (const char *tab = std::getenv("LUCIFER_TAB"))
        app.tab_awal(std::atoi(tab));
    if (const char *bot = std::getenv("LUCIFER_BOT"))
        app.bot_awal(bot);
    return app.run(argc, argv);
}
