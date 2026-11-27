// Zephyr Native Linux Desktop Client (C++17 + GTK3 + Cairo)
// 100% In-Memory Architecture calling libzephyr_core directly via C-ABI

#include "zephyr_core.h"
#include <gtk/gtk.h>
#include <vector>
#include <string>
#include <cstring>
#include <iostream>

static const char* ZEPHYR_CSS = R"(
    window {
        background-color: #0f1117;
        color: #e2e8f0;
        font-family: 'Segoe UI', 'Ubuntu', sans-serif;
    }
    headerbar, .titlebar {
        background-color: #151922;
        border-bottom: 1px solid #262e3f;
    }
    .top-nav button {
        background: transparent;
        color: #94a3b8;
        border: none;
        border-bottom: 2px solid transparent;
        border-radius: 0;
        padding: 8px 16px;
        font-weight: 600;
        font-size: 13px;
    }
    .top-nav button:checked, .top-nav button.active {
        color: #ffffff;
        border-bottom: 2px solid #10b981;
        background-color: #1e2638;
    }
    .sidebar {
        background-color: #151922;
        border-right: 1px solid #262e3f;
    }
    .card {
        background-color: #171d2b;
        border: 1px solid #262e3f;
        border-radius: 8px;
        padding: 12px;
    }
    .card-title {
        color: #cbd5e1;
        font-weight: bold;
        font-size: 13px;
    }
    .stat-label {
        color: #64748b;
        font-size: 12px;
    }
    .stat-val {
        color: #f8fafc;
        font-weight: 600;
        font-size: 12px;
    }
    .status-online {
        color: #10b981;
        font-weight: bold;
    }
    .btn-primary {
        background-color: #10b981;
        color: #ffffff;
        font-weight: bold;
        border-radius: 6px;
        border: none;
        padding: 6px 12px;
    }
    .btn-secondary {
        background-color: #262e3f;
        color: #e2e8f0;
        border-radius: 6px;
        border: 1px solid #334155;
        padding: 6px 12px;
    }
    .btn-danger {
        background-color: #ef4444;
        color: #ffffff;
        border-radius: 6px;
        border: none;
        padding: 6px 12px;
    }
    entry {
        background-color: #0f1117;
        border: 1px solid #262e3f;
        color: #f8fafc;
        border-radius: 6px;
        padding: 6px 10px;
    }
)";

struct AppState {
    GtkWidget* window;
    GtkWidget* main_stack;
    GtkWidget* bot_sub_stack;
    GtkWidget* fleet_list;
    GtkWidget* lbl_bot_name;
    GtkWidget* lbl_bot_status;
    GtkWidget* world_drawing_area;
    GtkListStore* store_inventory;
    GtkListStore* store_players;
    size_t active_bot_idx;
};

static AppState g_app;

static gboolean on_draw_world(GtkWidget* widget, cairo_t* cr, gpointer user_data) {
    (void)widget;
    (void)user_data;

    // Background sky
    cairo_set_source_rgb(cr, 0.08, 0.12, 0.20);
    cairo_paint(cr);

    // Fetch live tile data directly from in-RAM Rust engine
    const CWorldTile* tiles = zephyr_bot_get_tiles(g_app.active_bot_idx);
    if (!tiles) {
        cairo_set_source_rgb(cr, 0.5, 0.5, 0.5);
        cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 14.0);
        cairo_move_to(cr, 20.0, 40.0);
        cairo_show_text(cr, "Loading world from RAM...");
        return FALSE;
    }

    // Render 100x60 grid tiles
    double tile_size = 12.0;
    for (int y = 0; y < 60; ++y) {
        for (int x = 0; x < 100; ++x) {
            const CWorldTile& t = tiles[y * 100 + x];
            if (t.fg != 0) {
                if (t.fg == 2) {
                    cairo_set_source_rgb(cr, 0.45, 0.28, 0.15); // Dirt
                } else if (t.fg == 4) {
                    cairo_set_source_rgb(cr, 0.90, 0.30, 0.10); // Lava
                } else if (t.fg == 8) {
                    cairo_set_source_rgb(cr, 0.20, 0.20, 0.20); // Bedrock
                } else {
                    cairo_set_source_rgb(cr, 0.30, 0.60, 0.30); // Seeds/Trees
                }
                cairo_rectangle(cr, x * tile_size, y * tile_size, tile_size - 1.0, tile_size - 1.0);
                cairo_fill(cr);
            }
        }
    }

    // Draw active bot avatar
    CBotInfo info;
    if (zephyr_get_bot_info(g_app.active_bot_idx, &info)) {
        cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
        double bx = info.x * tile_size;
        double by = info.y * tile_size;
        cairo_arc(cr, bx + tile_size / 2.0, by + tile_size / 2.0, tile_size / 1.5, 0, 2 * 3.14159);
        cairo_fill(cr);

        cairo_set_source_rgb(cr, 0.1, 0.9, 0.2);
        cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 10.0);
        cairo_move_to(cr, bx - 10.0, by - 4.0);
        cairo_show_text(cr, info.name);
    }

    return FALSE;
}

static gboolean on_tick_refresh(gpointer user_data) {
    (void)user_data;

    size_t count = zephyr_bot_count();
    if (count > 0 && g_app.active_bot_idx < count) {
        CBotInfo info;
        if (zephyr_get_bot_info(g_app.active_bot_idx, &info)) {
            gtk_label_set_text(GTK_LABEL(g_app.lbl_bot_name), info.name);
            std::string st = std::string(info.status) + " (" + info.world + ")";
            gtk_label_set_text(GTK_LABEL(g_app.lbl_bot_status), st.c_str());
        }
    }

    if (g_app.world_drawing_area) {
        gtk_widget_queue_draw(g_app.world_drawing_area);
    }
    return TRUE;
}

int main(int argc, char** argv) {
    gtk_init(&argc, &argv);

    // 1. Initialize Zephyr Core directly in RAM
    if (!zephyr_init()) {
        std::cerr << "Failed to initialize native Zephyr Core in RAM!" << std::endl;
        return 1;
    }

    // Load custom Zephyr CSS
    GtkCssProvider* provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(provider, ZEPHYR_CSS, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
    );

    // 2. Main Window
    g_app.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_app.window), "Zephyr by Arvy v 1.0.5");
    gtk_window_set_default_size(GTK_WINDOW(g_app.window), 1065, 599);
    g_signal_connect(g_app.window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget* root_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(g_app.window), root_box);

    // 3. Top Navigation Bar (Zephyr layout: Bots, List, Executor, Proxy, Database, Tools, Settings)
    GtkWidget* top_nav = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(top_nav), "top-nav");
    gtk_style_context_add_class(gtk_widget_get_style_context(top_nav), "titlebar");

    GtkWidget* lbl_brand = gtk_label_new("  Zephyr  v1.0.5  ");
    gtk_style_context_add_class(gtk_widget_get_style_context(lbl_brand), "card-title");
    gtk_box_pack_start(GTK_BOX(top_nav), lbl_brand, FALSE, FALSE, 8);

    const char* tabs[] = {"Bots", "List", "Executor", "Proxy", "Database", "Tools"};
    for (const char* t : tabs) {
        GtkWidget* btn = gtk_button_new_with_label(t);
        gtk_box_pack_start(GTK_BOX(top_nav), btn, FALSE, FALSE, 0);
    }

    GtkWidget* btn_settings = gtk_button_new_with_label("⚙ Settings");
    gtk_box_pack_end(GTK_BOX(top_nav), btn_settings, FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(root_box), top_nav, FALSE, FALSE, 0);

    // 4. Main Body: Split into Fleet Sidebar (Left) and Bot Workspace (Right)
    GtkWidget* body_paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_paned_set_position(GTK_PANED(body_paned), 280);
    gtk_box_pack_start(GTK_BOX(root_box), body_paned, TRUE, TRUE, 0);

    // --- LEFT SIDEBAR (Fleet) ---
    GtkWidget* sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(sidebar), "sidebar");
    gtk_container_set_border_width(GTK_CONTAINER(sidebar), 8);

    GtkWidget* btn_add_bot = gtk_button_new_with_label("+ Add bot");
    gtk_style_context_add_class(gtk_widget_get_style_context(btn_add_bot), "btn-primary");
    gtk_box_pack_start(GTK_BOX(sidebar), btn_add_bot, FALSE, FALSE, 0);

    GtkWidget* search_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    GtkWidget* entry_search = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_search), "Search bots...");
    GtkWidget* btn_clear = gtk_button_new_with_label("Clear");
    gtk_style_context_add_class(gtk_widget_get_style_context(btn_clear), "btn-secondary");
    gtk_box_pack_start(GTK_BOX(search_box), entry_search, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(search_box), btn_clear, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(sidebar), search_box, FALSE, FALSE, 0);

    GtkWidget* scroll_fleet = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll_fleet), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    g_app.fleet_list = gtk_list_box_new();
    gtk_container_add(GTK_CONTAINER(scroll_fleet), g_app.fleet_list);
    gtk_box_pack_start(GTK_BOX(sidebar), scroll_fleet, TRUE, TRUE, 0);

    // Populate initial bot in sidebar
    CBotInfo bot0;
    if (zephyr_get_bot_info(0, &bot0)) {
        GtkWidget* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget* chk = gtk_check_button_new();
        GtkWidget* lbl_name = gtk_label_new(bot0.name);
        gtk_style_context_add_class(gtk_widget_get_style_context(lbl_name), "status-online");
        GtkWidget* lbl_wr = gtk_label_new(bot0.world);
        gtk_style_context_add_class(gtk_widget_get_style_context(lbl_wr), "stat-label");

        gtk_box_pack_start(GTK_BOX(row), chk, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row), lbl_name, TRUE, TRUE, 0);
        gtk_box_pack_end(GTK_BOX(row), lbl_wr, FALSE, FALSE, 0);
        gtk_list_box_insert(GTK_LIST_BOX(g_app.fleet_list), row, -1);
    }

    GtkWidget* fleet_ctrls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    GtkWidget* btn_start_all = gtk_button_new_with_label("Start all");
    gtk_style_context_add_class(gtk_widget_get_style_context(btn_start_all), "btn-secondary");
    GtkWidget* btn_stop_all = gtk_button_new_with_label("Stop all");
    gtk_style_context_add_class(gtk_widget_get_style_context(btn_stop_all), "btn-secondary");
    GtkWidget* btn_remove = gtk_button_new_with_label("Remove");
    gtk_style_context_add_class(gtk_widget_get_style_context(btn_remove), "btn-danger");
    gtk_box_pack_start(GTK_BOX(fleet_ctrls), btn_start_all, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(fleet_ctrls), btn_stop_all, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(fleet_ctrls), btn_remove, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(sidebar), fleet_ctrls, FALSE, FALSE, 0);

    gtk_paned_pack1(GTK_PANED(body_paned), sidebar, FALSE, FALSE);

    // --- RIGHT WORKSPACE (Bot Details) ---
    GtkWidget* workspace = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

    // Workspace Header
    GtkWidget* ws_header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(ws_header), "card");
    g_app.lbl_bot_name = gtk_label_new("IsanLucu");
    gtk_style_context_add_class(gtk_widget_get_style_context(g_app.lbl_bot_name), "card-title");
    g_app.lbl_bot_status = gtk_label_new("In World (ISANHUJI)");
    gtk_style_context_add_class(gtk_widget_get_style_context(g_app.lbl_bot_status), "status-online");

    gtk_box_pack_start(GTK_BOX(ws_header), g_app.lbl_bot_name, FALSE, FALSE, 4);
    gtk_box_pack_end(GTK_BOX(ws_header), g_app.lbl_bot_status, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(workspace), ws_header, FALSE, FALSE, 4);

    // 7 Sub-tabs Notebook
    GtkWidget* notebook = gtk_notebook_new();
    gtk_box_pack_start(GTK_BOX(workspace), notebook, TRUE, TRUE, 0);

    // 1. Tab Main
    GtkWidget* tab_main = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(tab_main), 8);
    gtk_grid_set_column_spacing(GTK_GRID(tab_main), 8);
    gtk_container_set_border_width(GTK_CONTAINER(tab_main), 8);

    GtkWidget* card_info = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(card_info), "card");
    gtk_box_pack_start(GTK_BOX(card_info), gtk_label_new("Bot Information"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card_info), gtk_label_new("Activity: idle"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card_info), gtk_label_new("Ping: 120 ms"), FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(tab_main), card_info, 0, 0, 1, 1);

    GtkWidget* card_move = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(card_move), "card");
    gtk_box_pack_start(GTK_BOX(card_move), gtk_label_new("Movement & Controls"), FALSE, FALSE, 0);
    GtkWidget* btn_respawn = gtk_button_new_with_label("Respawn");
    gtk_style_context_add_class(gtk_widget_get_style_context(btn_respawn), "btn-secondary");
    gtk_box_pack_start(GTK_BOX(card_move), btn_respawn, FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(tab_main), card_move, 1, 0, 1, 1);

    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), tab_main, gtk_label_new("Main"));

    // 2. Tab World (2D Map Canvas)
    GtkWidget* tab_world = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    g_app.world_drawing_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(g_app.world_drawing_area, 600, 360);
    g_signal_connect(g_app.world_drawing_area, "draw", G_CALLBACK(on_draw_world), NULL);
    gtk_box_pack_start(GTK_BOX(tab_world), g_app.world_drawing_area, TRUE, TRUE, 0);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), tab_world, gtk_label_new("World"));

    // 3. Tab Inventory
    GtkWidget* tab_inv = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_box_pack_start(GTK_BOX(tab_inv), gtk_label_new("9 item stacks, 9 of 16 slots used"), FALSE, FALSE, 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), tab_inv, gtk_label_new("Inventory"));

    // 4. Tab Players
    GtkWidget* tab_players = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_box_pack_start(GTK_BOX(tab_players), gtk_label_new("1 player in world (IsanLucu)"), FALSE, FALSE, 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), tab_players, gtk_label_new("Players"));

    // 5. Tab Automation (16 Tasks)
    GtkWidget* tab_auto = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_box_pack_start(GTK_BOX(tab_auto), gtk_label_new("Tasks: Farm, Dirt Farm, Spam, Fish, Malady, Geiger, Clear World"), FALSE, FALSE, 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), tab_auto, gtk_label_new("Automation"));

    // 6. Tab Rotation
    GtkWidget* tab_rot = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_box_pack_start(GTK_BOX(tab_rot), gtk_label_new("Rotation: Farm -> Home PnB -> Seed Storage"), FALSE, FALSE, 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), tab_rot, gtk_label_new("Rotation"));

    // 7. Tab Logs
    GtkWidget* tab_logs = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_box_pack_start(GTK_BOX(tab_logs), gtk_label_new("Zephyr Packet & Event Log"), FALSE, FALSE, 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), tab_logs, gtk_label_new("Logs"));

    gtk_paned_pack2(GTK_PANED(body_paned), workspace, TRUE, FALSE);

    // 5. Setup live 60 FPS in-memory tick
    g_timeout_add(100, on_tick_refresh, NULL);

    gtk_widget_show_all(g_app.window);
    gtk_main();

    // 6. Cleanup native Rust engine on quit
    zephyr_cleanup();
    return 0;
}
