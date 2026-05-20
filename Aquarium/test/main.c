/* main.c - Complete GUI Implementation */
#include "aquarium.h"

// Global objects
window *main_window;
Aquarium *aquarium;
GtkWidget *notebook;
GtkWidget *stats_label;

// Callbacks for UI
void on_add_fish_clicked(GtkWidget *widget, gpointer data) {
    GtkComboBox *image_combo = GTK_COMBO_BOX(aquarium->image_combo);
    GtkSpinButton *size_spin = GTK_SPIN_BUTTON(aquarium->size_spinner);
    GtkSpinButton *level_spin = GTK_SPIN_BUTTON(aquarium->level_spinner);
    GtkEntry *name_entry = GTK_ENTRY(aquarium->name_entry);
    GtkComboBox *group_combo = GTK_COMBO_BOX(aquarium->group_combo);
    
    // Get selected image
    GtkTreeIter iter;
    GtkTreeModel *model = gtk_combo_box_get_model(image_combo);
    if (!gtk_combo_box_get_active_iter(image_combo, &iter)) return;
    
    char *image_name = NULL;
    char *image_path = NULL;
    int fish_type = 0;
    int default_size = 0;
    int predator_level = 0;
    
    gtk_tree_model_get(model, &iter, 0, &image_name, 1, &image_path, 
                       2, &fish_type, 3, &default_size, 4, &predator_level, -1);
    
    // Get values from UI
    int size = gtk_spin_button_get_value_as_int(size_spin);
    int level = gtk_spin_button_get_value_as_int(level_spin);
    const char *name = gtk_entry_get_text(name_entry);
    
    // Get group
    GtkTreeIter group_iter;
    GtkTreeModel *group_model = gtk_combo_box_get_model(group_combo);
    int group_id = 0;
    if (gtk_combo_box_get_active_iter(group_combo, &group_iter)) {
        gtk_tree_model_get(group_model, &group_iter, 1, &group_id, -1);
    }
    
    // Validate predator level
    if (fish_type != FISH_TYPE_NORMAL && level == 0) {
        level = 1;
    }
    
    // Override size for predators if needed
    if (fish_type != FISH_TYPE_NORMAL && size < 3) {
        size = 3;
        gtk_spin_button_set_value(size_spin, size);
    }
    
    // Use default name if none provided
    char *fish_name;
    if (name && strlen(name) > 0) {
        fish_name = strdup(name);
    } else {
        fish_name = strdup(image_name);
    }
    
    // Add the fish
    add_fish_with_image(aquarium, image_path, fish_name, fish_type, size, level, group_id);
    
    // Clear name entry
    gtk_entry_set_text(name_entry, "");
    gtk_spin_button_set_value(size_spin, default_size);
    gtk_spin_button_set_value(level_spin, predator_level);
    
    g_free(image_name);
    g_free(image_path);
    free(fish_name);
}

void on_remove_fish_clicked(GtkWidget *widget, gpointer data) {
    remove_last_fish(aquarium);
    refresh_group_combo(aquarium);
    update_statistics(aquarium);
    gtk_widget_queue_draw(aquarium->drawing_area);
}

void on_merge_groups_clicked(GtkWidget *widget, gpointer data) {
    if (aquarium->groups && aquarium->groups->next) {
        merge_groups(aquarium, aquarium->groups->id, aquarium->groups->next->id);
        refresh_group_combo(aquarium);
        update_statistics(aquarium);
        gtk_widget_queue_draw(aquarium->drawing_area);
    }
}

void on_split_group_clicked(GtkWidget *widget, gpointer data) {
    if (aquarium->groups) {
        split_group(aquarium, aquarium->groups->id);
        refresh_group_combo(aquarium);
        update_statistics(aquarium);
        gtk_widget_queue_draw(aquarium->drawing_area);
    }
}

void on_clear_all_clicked(GtkWidget *widget, gpointer data) {
    while (aquarium->fish_count > 0) {
        remove_last_fish(aquarium);
    }
    refresh_group_combo(aquarium);
    update_statistics(aquarium);
    gtk_widget_queue_draw(aquarium->drawing_area);
}

void on_tab_changed(GtkNotebook *notebook, gpointer page, guint page_num, gpointer data) {
    aquarium->current_tab = page_num;
}

void on_image_selected(GtkComboBox *combo, gpointer data) {
    GtkTreeIter iter;
    GtkTreeModel *model = gtk_combo_box_get_model(combo);
    
    if (gtk_combo_box_get_active_iter(combo, &iter)) {
        int fish_type = 0;
        int default_size = 0;
        int predator_level = 0;
        
        gtk_tree_model_get(model, &iter, 2, &fish_type, 3, &default_size, 4, &predator_level, -1);
        
        // Update UI based on fish type
        gtk_widget_set_sensitive(aquarium->level_spinner, fish_type != FISH_TYPE_NORMAL);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(aquarium->size_spinner), default_size);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(aquarium->level_spinner), predator_level);
        
        if (fish_type != FISH_TYPE_NORMAL) {
            gtk_spin_button_set_range(GTK_SPIN_BUTTON(aquarium->size_spinner), 3, 5);
        } else {
            gtk_spin_button_set_range(GTK_SPIN_BUTTON(aquarium->size_spinner), 1, 4);
        }
    }
}

gboolean on_preview_draw(GtkWidget *widget, cairo_t *cr, gpointer data) {
    GtkComboBox *combo = GTK_COMBO_BOX(data);
    GtkTreeIter iter;
    GtkTreeModel *model = gtk_combo_box_get_model(combo);
    
    if (gtk_combo_box_get_active_iter(combo, &iter)) {
        char *image_path = NULL;
        gtk_tree_model_get(model, &iter, 1, &image_path, -1);
        
        if (image_path && g_file_test(image_path, G_FILE_TEST_EXISTS)) {
            GdkPixbuf *pixbuf = gdk_pixbuf_new_from_file(image_path, NULL);
            if (pixbuf) {
                // Scale to fit preview area
                GdkPixbuf *scaled = gdk_pixbuf_scale_simple(pixbuf, 100, 80, GDK_INTERP_BILINEAR);
                gdk_cairo_set_source_pixbuf(cr, scaled, 10, 10);
                cairo_paint(cr);
                g_object_unref(scaled);
                g_object_unref(pixbuf);
            }
            g_free(image_path);
        } else {
            // Draw placeholder
            cairo_set_source_rgb(cr, 0.3, 0.6, 0.9);
            cairo_rectangle(cr, 10, 10, 100, 80);
            cairo_fill(cr);
            cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 12);
            cairo_move_to(cr, 25, 50);
            cairo_show_text(cr, "Fish");
            if (image_path) g_free(image_path);
        }
    }
    return TRUE;
}

GtkWidget* create_fish_creation_panel(Aquarium *aq) {
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 10);
    
    // Title
    GtkWidget *title = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(title), "<span size='large' weight='bold'>Add New Fish</span>");
    gtk_box_pack_start(GTK_BOX(vbox), title, FALSE, FALSE, 0);
    
    // Fish Type / Image selection
    GtkWidget *image_label = gtk_label_new("Select Fish Species:");
    gtk_box_pack_start(GTK_BOX(vbox), image_label, FALSE, FALSE, 5);
    
    GtkListStore *image_store = gtk_list_store_new(5, G_TYPE_STRING, G_TYPE_STRING, 
                                                    G_TYPE_INT, G_TYPE_INT, G_TYPE_INT);
    
    for (int i = 0; i < aq->image_count; i++) {
        GtkTreeIter iter;
        gtk_list_store_append(image_store, &iter);
        gtk_list_store_set(image_store, &iter, 
                          0, aq->available_images[i]->name,
                          1, aq->available_images[i]->path,
                          2, aq->available_images[i]->type,
                          3, aq->available_images[i]->size,
                          4, aq->available_images[i]->predator_level, -1);
    }
    
    GtkWidget *image_combo = gtk_combo_box_new_with_model(GTK_TREE_MODEL(image_store));
    aq->image_combo = image_combo;
    
    GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
    gtk_cell_layout_pack_start(GTK_CELL_LAYOUT(image_combo), renderer, TRUE);
    gtk_cell_layout_set_attributes(GTK_CELL_LAYOUT(image_combo), renderer, "text", 0, NULL);
    
    g_signal_connect(image_combo, "changed", G_CALLBACK(on_image_selected), aq);
    gtk_box_pack_start(GTK_BOX(vbox), image_combo, FALSE, FALSE, 0);
    
    // Preview area
    GtkWidget *preview_frame = gtk_frame_new("Preview");
    GtkWidget *preview_da = gtk_drawing_area_new();
    gtk_widget_set_size_request(preview_da, 120, 100);
    g_signal_connect(preview_da, "draw", G_CALLBACK(on_preview_draw), image_combo);
    gtk_container_add(GTK_CONTAINER(preview_frame), preview_da);
    gtk_box_pack_start(GTK_BOX(vbox), preview_frame, FALSE, FALSE, 10);
    
    // Name entry
    GtkWidget *name_label = gtk_label_new("Fish Name (optional):");
    gtk_box_pack_start(GTK_BOX(vbox), name_label, FALSE, FALSE, 5);
    
    GtkWidget *name_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(name_entry), "e.g., Nemo, Sharky, etc.");
    aq->name_entry = name_entry;
    gtk_box_pack_start(GTK_BOX(vbox), name_entry, FALSE, FALSE, 0);
    
    // Size selection
    GtkWidget *size_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *size_label = gtk_label_new("Size (1-5):");
    gtk_box_pack_start(GTK_BOX(size_box), size_label, FALSE, FALSE, 0);
    
    GtkWidget *size_spinner = gtk_spin_button_new_with_range(1, 5, 1);
    aq->size_spinner = size_spinner;
    gtk_box_pack_start(GTK_BOX(size_box), size_spinner, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), size_box, FALSE, FALSE, 5);
    
    // Predator level (only for predators)
    GtkWidget *level_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *level_label = gtk_label_new("Predator Level (1-4):");
    gtk_box_pack_start(GTK_BOX(level_box), level_label, FALSE, FALSE, 0);
    
    GtkWidget *level_spinner = gtk_spin_button_new_with_range(1, 4, 1);
    aq->level_spinner = level_spinner;
    gtk_widget_set_sensitive(level_spinner, FALSE);
    gtk_box_pack_start(GTK_BOX(level_box), level_spinner, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), level_box, FALSE, FALSE, 5);
    
    // Level info
    GtkWidget *level_info = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(level_info), 
                         "<span size='small'>Level 1: Eats size 1-2 | Level 2: Eats size 1-3\n"
                         "Level 3: Eats size 1-4 | Level 4: Eats all fish</span>");
    gtk_box_pack_start(GTK_BOX(vbox), level_info, FALSE, FALSE, 5);
    
    // Group selection
    GtkWidget *group_label = gtk_label_new("Add to Group:");
    gtk_box_pack_start(GTK_BOX(vbox), group_label, FALSE, FALSE, 5);
    
    GtkListStore *group_store = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_INT);
    GtkWidget *group_combo = gtk_combo_box_new_with_model(GTK_TREE_MODEL(group_store));
    aq->group_combo = group_combo;
    
    renderer = gtk_cell_renderer_text_new();
    gtk_cell_layout_pack_start(GTK_CELL_LAYOUT(group_combo), renderer, TRUE);
    gtk_cell_layout_set_attributes(GTK_CELL_LAYOUT(group_combo), renderer, "text", 0, NULL);
    
    gtk_box_pack_start(GTK_BOX(vbox), group_combo, FALSE, FALSE, 0);
    
    // Add button
    GtkWidget *add_button = gtk_button_new_with_label("➕ Add Fish to Aquarium");
    gtk_widget_set_name(add_button, "add-button");
    g_signal_connect(add_button, "clicked", G_CALLBACK(on_add_fish_clicked), aq);
    gtk_box_pack_start(GTK_BOX(vbox), add_button, FALSE, FALSE, 15);
    
    return vbox;
}

GtkWidget* create_group_management_panel(Aquarium *aq) {
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 10);
    
    // Title
    GtkWidget *title = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(title), "<span size='large' weight='bold'>Group Management</span>");
    gtk_box_pack_start(GTK_BOX(vbox), title, FALSE, FALSE, 0);
    
    // Stats display
    GtkWidget *stats_frame = gtk_frame_new("Aquarium Statistics");
    stats_label = gtk_label_new("Loading...");
    gtk_label_set_xalign(GTK_LABEL(stats_label), 0);
    gtk_container_add(GTK_CONTAINER(stats_frame), stats_label);
    gtk_box_pack_start(GTK_BOX(vbox), stats_frame, FALSE, FALSE, 10);
    aq->stats_label = stats_label;
    
    // Group info
    GtkWidget *info_label = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(info_label), 
                         "<b>Group Information:</b>\n"
                         "• Each group has a leader (marked with 👑)\n"
                         "• Members follow the leader\n"
                         "• Groups can be merged or split\n"
                         "• Predators and normal fish cannot mix");
    gtk_label_set_xalign(GTK_LABEL(info_label), 0);
    gtk_box_pack_start(GTK_BOX(vbox), info_label, FALSE, FALSE, 10);
    
    // Merge button
    GtkWidget *merge_button = gtk_button_new_with_label("🔗 Merge First Two Groups");
    g_signal_connect(merge_button, "clicked", G_CALLBACK(on_merge_groups_clicked), aq);
    gtk_box_pack_start(GTK_BOX(vbox), merge_button, FALSE, FALSE, 5);
    
    // Split button
    GtkWidget *split_button = gtk_button_new_with_label("✂️ Split First Group");
    g_signal_connect(split_button, "clicked", G_CALLBACK(on_split_group_clicked), aq);
    gtk_box_pack_start(GTK_BOX(vbox), split_button, FALSE, FALSE, 5);
    
    // Separator
    GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_pack_start(GTK_BOX(vbox), sep, FALSE, FALSE, 10);
    
    // Fish removal
    GtkWidget *remove_label = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(remove_label), "<b>Fish Removal:</b>");
    gtk_label_set_xalign(GTK_LABEL(remove_label), 0);
    gtk_box_pack_start(GTK_BOX(vbox), remove_label, FALSE, FALSE, 0);
    
    GtkWidget *remove_button = gtk_button_new_with_label("🗑️ Remove Last Added Fish");
    g_signal_connect(remove_button, "clicked", G_CALLBACK(on_remove_fish_clicked), aq);
    gtk_box_pack_start(GTK_BOX(vbox), remove_button, FALSE, FALSE, 5);
    
    GtkWidget *clear_button = gtk_button_new_with_label("⚠️ Clear All Fish");
    gtk_widget_set_name(clear_button, "clear-button");
    g_signal_connect(clear_button, "clicked", G_CALLBACK(on_clear_all_clicked), aq);
    gtk_box_pack_start(GTK_BOX(vbox), clear_button, FALSE, FALSE, 5);
    
    // Instructions
    GtkWidget *instructions = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(instructions), 
                         "<span size='small'>\n"
                         "<b>Controls:</b>\n"
                         "• Hover mouse over fish → Fish flees\n"
                         "• Click on fish → Select and view stats\n"
                         "• Predators automatically hunt smaller fish\n"
                         "• Sharks are apex predators!\n"
                         "• Health bars show fish vitality</span>");
    gtk_label_set_xalign(GTK_LABEL(instructions), 0);
    gtk_box_pack_start(GTK_BOX(vbox), instructions, FALSE, FALSE, 10);
    
    return vbox;
}

void apply_styling() {
    // Apply CSS styling
    GtkCssProvider *provider = gtk_css_provider_new();
    const char *css = 
        "#add-button { background-color: #2ecc71; color: white; font-weight: bold; margin: 5px; }"
        "#add-button:hover { background-color: #27ae60; }"
        "#clear-button { background-color: #e74c3c; color: white; }"
        "#clear-button:hover { background-color: #c0392b; }"
        "button { margin: 2px; padding: 5px; border-radius: 5px; }"
        "frame { margin: 5px; }"
        "label { margin: 2px; }";
    
    gtk_css_provider_load_from_data(provider, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
                                              GTK_STYLE_PROVIDER(provider),
                                              GTK_STYLE_PROVIDER_PRIORITY_USER);
    g_object_unref(provider);
}

gboolean on_key_press(GtkWidget *widget, GdkEventKey *event, gpointer data) {
    switch (event->keyval) {
        case GDK_KEY_plus:
        case GDK_KEY_equal:
            on_add_fish_clicked(NULL, data);
            return TRUE;
        case GDK_KEY_minus:
            on_remove_fish_clicked(NULL, data);
            return TRUE;
        case GDK_KEY_m:
        case GDK_KEY_M:
            on_merge_groups_clicked(NULL, data);
            return TRUE;
        case GDK_KEY_s:
        case GDK_KEY_S:
            on_split_group_clicked(NULL, data);
            return TRUE;
        case GDK_KEY_c:
        case GDK_KEY_C:
            on_clear_all_clicked(NULL, data);
            return TRUE;
        default:
            return FALSE;
    }
}

gboolean on_timeout_update_stats(gpointer data) {
    update_statistics((Aquarium*)data);
    return TRUE;
}

int main(int argc, char *argv[]) {
    ProgramStart();
    
    // Create main window
    main_window = create_window();
    main_window->title = "Aquarium Simulator - Realistic Fish Ecosystem";
    main_window->width = AQUARIUM_WIDTH + 300;  // Extra for sidebar
    main_window->height = AQUARIUM_HEIGHT + 50;
    main_window->resizable = FALSE;
    main_window->bg_color = "#1a1a2e";
    update_window(main_window);
    
    // Initialize aquarium
    aquarium = init_aquarium();
    
    // Create main horizontal box
    GtkWidget *main_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    
    // Create sidebar (right side)
    GtkWidget *sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_size_request(sidebar, 300, -1);
    gtk_widget_set_name(sidebar, "sidebar");
    
    // Create notebook for tabs
    notebook = gtk_notebook_new();
    
    // Create panels
    GtkWidget *fish_panel = create_fish_creation_panel(aquarium);
    GtkWidget *group_panel = create_group_management_panel(aquarium);
    
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), fish_panel, 
                             gtk_label_new("🐟 Add Fish"));
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), group_panel, 
                             gtk_label_new("👥 Groups"));
    
    g_signal_connect(notebook, "switch-page", G_CALLBACK(on_tab_changed), aquarium);
    
    gtk_box_pack_start(GTK_BOX(sidebar), notebook, TRUE, TRUE, 0);
    
    // Create aquarium drawing area
    aquarium->drawing_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(aquarium->drawing_area, AQUARIUM_WIDTH, AQUARIUM_HEIGHT);
    gtk_widget_add_events(aquarium->drawing_area, GDK_POINTER_MOTION_MASK | GDK_BUTTON_PRESS_MASK);
    
    g_signal_connect(aquarium->drawing_area, "draw", G_CALLBACK(draw_aquarium), aquarium);
    g_signal_connect(aquarium->drawing_area, "motion-notify-event", G_CALLBACK(on_mouse_move), aquarium);
    g_signal_connect(aquarium->drawing_area, "button-press-event", G_CALLBACK(on_mouse_click), aquarium);
    
    // Pack main layout
    gtk_box_pack_start(GTK_BOX(main_hbox), aquarium->drawing_area, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(main_hbox), sidebar, FALSE, FALSE, 0);
    
    add_to_window(main_window, main_hbox);
    
    // Apply styling
    apply_styling();
    
    // Refresh group combo
    refresh_group_combo(aquarium);
    update_statistics(aquarium);
    
    // Start movement timer
    aquarium->movement_timer = g_timeout_add(MOVEMENT_INTERVAL, movement_timer_callback, aquarium);
    
    // Update stats every second
    g_timeout_add(1000, on_timeout_update_stats, aquarium);
    
    // Connect key press event
    g_signal_connect(main_window->win, "key-press-event", G_CALLBACK(on_key_press), aquarium);
    
    // Display window
    display_window(main_window);
    
    // Start main loop
    MainStart();
    
    // Cleanup
    cleanup_aquarium(aquarium);
    ProgramEnd();
    
    return 0;
}