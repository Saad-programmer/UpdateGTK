// aquarium.c - Complete fixed aquarium simulator

#include "aquarium.h"

Aquarium *g_aquarium = NULL;

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ============================================================================
// UTILITY FUNCTIONS
// ============================================================================

float clamp(float value, float min, float max) {
    if (value < min) return min;
    if (value > max) return max;
    return value;
}

float lerp(float a, float b, float t) {
    return a + (b - a) * clamp(t, 0.0f, 1.0f);
}

double get_current_time(void) {
    return g_get_real_time() / 1000000.0;
}

float wrap_distance(Fish *a, Fish *b) {
    if (!g_aquarium) return 1000;
    
    float dx = a->x - b->x;
    float dy = a->y - b->y;

    if (dx > g_aquarium->width / 2) {
        dx = dx - g_aquarium->width;
    } else if (dx < -g_aquarium->width / 2) {
        dx = dx + g_aquarium->width;
    }

    if (dy > g_aquarium->height / 2) {
        dy = dy - g_aquarium->height;
    } else if (dy < -g_aquarium->height / 2) {
        dy = dy + g_aquarium->height;
    }

    return sqrt(dx * dx + dy * dy);
}

void cairo_round_rectangle(cairo_t *cr, double x, double y, double w, double h, double r) {
    cairo_move_to(cr, x + r, y);
    cairo_line_to(cr, x + w - r, y);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI/2, 0);
    cairo_line_to(cr, x + w, y + h - r);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI/2);
    cairo_line_to(cr, x + r, y + h);
    cairo_arc(cr, x + r, y + h - r, r, M_PI/2, M_PI);
    cairo_line_to(cr, x, y + r);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3*M_PI/2);
    cairo_close_path(cr);
}

void cairo_ellipse(cairo_t *cr, double x, double y, double rx, double ry) {
    cairo_save(cr);
    cairo_translate(cr, x, y);
    cairo_scale(cr, 1.0, ry / rx);
    cairo_arc(cr, 0, 0, rx, 0, 2 * M_PI);
    cairo_restore(cr);
}

void show_message(const char *msg) {
    GtkWidget *dialog = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL,
                                               GTK_MESSAGE_INFO, GTK_BUTTONS_OK, "%s", msg);
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
}

void update_ui_info(void) {
    if (!g_aquarium || !g_aquarium->info_label) return;
    
    char info[512];
    snprintf(info, sizeof(info),
             "🐟 Fish: %d | 🎂 Born: %d | 💀 Dead: %d | 🍽️ Eats: %d | 💧 Water: %.0f%% | ⚡ Speed: %.1fx",
             count_alive_fish(),
             g_aquarium->total_births,
             g_aquarium->total_fish_dead,
             g_aquarium->total_eats,
             g_aquarium->env.stats.water_quality,
             g_aquarium->simulation_speed);
    
    gtk_label_set_text(GTK_LABEL(g_aquarium->info_label), info);
}

int count_alive_fish(void) {
    if (!g_aquarium) return 0;
    int count = 0;
    Fish *current = g_aquarium->fish_list;
    while (current) {
        if (current->is_alive) count++;
        current = current->next;
    }
    return count;
}

// ============================================================================
// SIDEBAR TOGGLE
// ============================================================================

void toggle_sidebar(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    
    g_aquarium->sidebar_visible = !g_aquarium->sidebar_visible;
    gtk_revealer_set_reveal_child(GTK_REVEALER(g_aquarium->sidebar_revealer), 
                                   g_aquarium->sidebar_visible);
    
    GtkWidget *toggle_btn = GTK_WIDGET(data);
    if (g_aquarium->sidebar_visible) {
        gtk_button_set_label(GTK_BUTTON(toggle_btn), "◀ Hide Menu");
    } else {
        gtk_button_set_label(GTK_BUTTON(toggle_btn), "▶ Show Menu");
    }
}

// ============================================================================
// WINDOW RESIZE HANDLER
// ============================================================================

void on_window_configure(GtkWidget *widget, GdkEventConfigure *event, gpointer data) {
    (void)widget;
    (void)data;
    
    if (g_aquarium) {
        g_aquarium->width = event->width;
        g_aquarium->height = event->height;
        gtk_widget_queue_draw(g_aquarium->drawing_area);
    }
}

// ============================================================================
// CREATE FISH DIALOG
// ============================================================================

void show_create_fish_dialog(void) {
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Create New Fish",
                        NULL, GTK_DIALOG_MODAL,
                        "_Cancel", GTK_RESPONSE_CANCEL,
                        "_Create", GTK_RESPONSE_ACCEPT, NULL);
    
    gtk_window_set_default_size(GTK_WINDOW(dialog), 450, 500);
    gtk_window_set_resizable(GTK_WINDOW(dialog), FALSE);
    
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 20);
    
    int row = 0;
    
    // Title
    GtkWidget *title = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(title), "<span size='large' weight='bold'>🐟 Create New Fish</span>");
    gtk_grid_attach(GTK_GRID(grid), title, 0, row++, 2, 1);
    
    // Species
    GtkWidget *species_label = gtk_label_new("Species Name:");
    gtk_widget_set_halign(species_label, GTK_ALIGN_START);
    GtkWidget *species_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(species_entry), "e.g., Tropical Fish");
    gtk_entry_set_text(GTK_ENTRY(species_entry), "Tropical Fish");
    gtk_grid_attach(GTK_GRID(grid), species_label, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), species_entry, 1, row, 1, 1);
    row++;
    
    // Size
    GtkWidget *size_label = gtk_label_new("Size (20-80 pixels):");
    gtk_widget_set_halign(size_label, GTK_ALIGN_START);
    GtkWidget *size_spin = gtk_spin_button_new_with_range(20, 80, 5);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(size_spin), 40);
    gtk_grid_attach(GTK_GRID(grid), size_label, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), size_spin, 1, row, 1, 1);
    row++;
    
    // Speed
    GtkWidget *speed_label = gtk_label_new("Speed (1-6):");
    gtk_widget_set_halign(speed_label, GTK_ALIGN_START);
    GtkWidget *speed_spin = gtk_spin_button_new_with_range(1, 6, 0.5);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(speed_spin), 2.5);
    gtk_grid_attach(GTK_GRID(grid), speed_label, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), speed_spin, 1, row, 1, 1);
    row++;
    
    // Type
    GtkWidget *type_label = gtk_label_new("Fish Type:");
    gtk_widget_set_halign(type_label, GTK_ALIGN_START);
    GtkWidget *type_combo = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(type_combo), "🐟 Prey");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(type_combo), "🦈 Predator");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(type_combo), "♻️ Scavenger");
    gtk_combo_box_set_active(GTK_COMBO_BOX(type_combo), 0);
    gtk_grid_attach(GTK_GRID(grid), type_label, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), type_combo, 1, row, 1, 1);
    row++;
    
    // Diet
    GtkWidget *diet_label = gtk_label_new("Diet:");
    gtk_widget_set_halign(diet_label, GTK_ALIGN_START);
    GtkWidget *diet_combo = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(diet_combo), "🌿 Herbivore");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(diet_combo), "🥩 Carnivore");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(diet_combo), "🍽️ Omnivore");
    gtk_combo_box_set_active(GTK_COMBO_BOX(diet_combo), 2);
    gtk_grid_attach(GTK_GRID(grid), diet_label, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), diet_combo, 1, row, 1, 1);
    row++;
    
    // Gender
    GtkWidget *gender_label = gtk_label_new("Gender:");
    gtk_widget_set_halign(gender_label, GTK_ALIGN_START);
    GtkWidget *gender_combo = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(gender_combo), "♂ Male");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(gender_combo), "♀ Female");
    gtk_combo_box_set_active(GTK_COMBO_BOX(gender_combo), rand() % 2);
    gtk_grid_attach(GTK_GRID(grid), gender_label, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), gender_combo, 1, row, 1, 1);
    row++;
    
    // Facing
    GtkWidget *facing_label = gtk_label_new("Initial Direction:");
    gtk_widget_set_halign(facing_label, GTK_ALIGN_START);
    GtkWidget *facing_combo = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(facing_combo), "→ Right");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(facing_combo), "← Left");
    gtk_combo_box_set_active(GTK_COMBO_BOX(facing_combo), 0);
    gtk_grid_attach(GTK_GRID(grid), facing_label, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), facing_combo, 1, row, 1, 1);
    row++;
    
    // Image
    GtkWidget *image_label = gtk_label_new("Custom Image (optional):");
    gtk_widget_set_halign(image_label, GTK_ALIGN_START);
    GtkWidget *image_button = gtk_file_chooser_button_new("Select PNG Image", GTK_FILE_CHOOSER_ACTION_OPEN);
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "PNG Images");
    gtk_file_filter_add_pattern(filter, "*.png");
    gtk_file_filter_add_pattern(filter, "*.PNG");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(image_button), filter);
    gtk_grid_attach(GTK_GRID(grid), image_label, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), image_button, 1, row, 1, 1);
    row++;
    
    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), grid);
    gtk_widget_show_all(dialog);
    
    // Store data in dialog
    g_object_set_data(G_OBJECT(dialog), "species", species_entry);
    g_object_set_data(G_OBJECT(dialog), "size", size_spin);
    g_object_set_data(G_OBJECT(dialog), "speed", speed_spin);
    g_object_set_data(G_OBJECT(dialog), "type", type_combo);
    g_object_set_data(G_OBJECT(dialog), "diet", diet_combo);
    g_object_set_data(G_OBJECT(dialog), "gender", gender_combo);
    g_object_set_data(G_OBJECT(dialog), "facing", facing_combo);
    g_object_set_data(G_OBJECT(dialog), "image", image_button);
    
    g_signal_connect(dialog, "response", G_CALLBACK(on_fish_dialog_response), NULL);
    gtk_widget_show_all(dialog);
}

void on_fish_dialog_response(GtkDialog *dialog, gint response_id, gpointer data) {
    (void)data;
    
    if (response_id == GTK_RESPONSE_ACCEPT) {
        const char *species = gtk_entry_get_text(g_object_get_data(G_OBJECT(dialog), "species"));
        float size = gtk_spin_button_get_value(g_object_get_data(G_OBJECT(dialog), "size"));
        float speed = gtk_spin_button_get_value(g_object_get_data(G_OBJECT(dialog), "speed"));
        
        int type_idx = gtk_combo_box_get_active(g_object_get_data(G_OBJECT(dialog), "type"));
        FishType type = type_idx == 1 ? TYPE_PREDATOR : (type_idx == 2 ? TYPE_SCAVENGER : TYPE_PREY);
        
        int diet_idx = gtk_combo_box_get_active(g_object_get_data(G_OBJECT(dialog), "diet"));
        DietType diet = diet_idx == 0 ? DIET_HERBIVORE : (diet_idx == 1 ? DIET_CARNIVORE : DIET_OMNIVORE);
        
        int gender_idx = gtk_combo_box_get_active(g_object_get_data(G_OBJECT(dialog), "gender"));
        Gender gender = gender_idx == 0 ? GENDER_MALE : GENDER_FEMALE;
        
        int facing_idx = gtk_combo_box_get_active(g_object_get_data(G_OBJECT(dialog), "facing"));
        FishDirection facing = facing_idx == 0 ? DIRECTION_RIGHT : DIRECTION_LEFT;
        
        char *image_path = gtk_file_chooser_get_filename(g_object_get_data(G_OBJECT(dialog), "image"));
        
        float x = 100 + rand() % (g_aquarium->width - 200);
        float y = 100 + rand() % (g_aquarium->height - 200);
        
        Fish *new_fish = create_fish(species, image_path, x, y, size, speed, type, diet, gender, facing);
        add_fish(new_fish);
        
        char msg[256];
        snprintf(msg, sizeof(msg), "✅ Added %s (ID: %d)", species, new_fish->id);
        show_message(msg);
        
        if (image_path) g_free(image_path);
        gtk_widget_queue_draw(g_aquarium->drawing_area);
    }
    gtk_widget_destroy(GTK_WIDGET(dialog));
}

// ============================================================================
// PARTICLE SYSTEM
// ============================================================================

void generate_particle(float x, float y, ParticleType type) {
    if (!g_aquarium) return;
    if (g_aquarium->env.particle_count >= MAX_PARTICLES - 1) return;
    
    int idx = g_aquarium->env.particle_count++;
    Particle *p = &g_aquarium->env.particles[idx];
    
    p->x = x;
    p->y = y;
    p->type = type;
    p->active = 1;
    
    switch (type) {
        case PARTICLE_BUBBLE:
            p->vx = (rand() % 20 - 10) / 100.0f;
            p->vy = -1.5f - (rand() % 100) / 100.0f;
            p->max_life = 1.5f + (rand() % 100) / 100.0f;
            break;
        case PARTICLE_FOOD:
            p->vx = (rand() % 40 - 20) / 100.0f;
            p->vy = (rand() % 20) / 100.0f;
            p->max_life = 3.0f;
            break;
        case PARTICLE_SAND:
            p->vx = (rand() % 40 - 20) / 100.0f;
            p->vy = 0.5f + (rand() % 50) / 100.0f;
            p->max_life = 2.0f;
            break;
    }
    p->life = p->max_life;
}

void update_particles(void) {
    if (!g_aquarium) return;
    
    for (int i = 0; i < g_aquarium->env.particle_count; i++) {
        Particle *p = &g_aquarium->env.particles[i];
        if (!p->active) continue;
        
        p->life -= 0.016f * g_aquarium->simulation_speed;
        p->x += p->vx * 60 * 0.016f;
        p->y += p->vy * 60 * 0.016f;
        
        if (p->life <= 0 || p->x < -100 || p->x > g_aquarium->width + 100 ||
            p->y < -100 || p->y > g_aquarium->height + 100) {
            p->active = 0;
            if (i < g_aquarium->env.particle_count - 1) {
                memcpy(p, &g_aquarium->env.particles[g_aquarium->env.particle_count - 1], sizeof(Particle));
            }
            g_aquarium->env.particle_count--;
            i--;
        }
    }
    
    if (rand() % 30 == 0) {
        Fish *fish = g_aquarium->fish_list;
        for (int i = 0; i < 3 && fish; i++) {
            if (fish->is_alive) {
                generate_particle(fish->x, fish->y + fish->size/2, PARTICLE_BUBBLE);
            }
            fish = fish->next;
        }
    }
}

// ============================================================================
// ENVIRONMENT FUNCTIONS
// ============================================================================

void update_weather(void) {
    if (!g_aquarium) return;
    
    static float weather_change_timer = 0;
    weather_change_timer += 0.016f;
    
    if (weather_change_timer > 45 + (rand() % 30)) {
        weather_change_timer = 0;
        WeatherType new_weather = (WeatherType)(rand() % 4);
        g_aquarium->env.weather.current_weather = new_weather;
        
        switch (new_weather) {
            case WEATHER_SUNNY:
                g_aquarium->env.weather.intensity = 0.2f;
                g_aquarium->env.stats.temperature = 24 + (rand() % 6);
                break;
            case WEATHER_CLOUDY:
                g_aquarium->env.weather.intensity = 0.5f;
                g_aquarium->env.stats.temperature = 20 + (rand() % 5);
                break;
            case WEATHER_RAINY:
                g_aquarium->env.weather.intensity = 0.7f;
                g_aquarium->env.stats.temperature = 18 + (rand() % 4);
                break;
            case WEATHER_STORM:
                g_aquarium->env.weather.intensity = 0.9f;
                g_aquarium->env.stats.temperature = 16 + (rand() % 4);
                break;
        }
        update_ui_info();
    }
    
    g_aquarium->env.weather.wind_direction = sin(get_current_time() * 0.1) * M_PI;
    g_aquarium->env.weather.wind_strength = g_aquarium->env.weather.intensity * 0.5;
}

void update_day_night_cycle(void) {
    if (!g_aquarium) return;
    
    static double last_update = 0;
    double now = get_current_time();
    
    g_aquarium->env.day_night_cycle += (now - last_update) / DAY_NIGHT_CYCLE_DURATION;
    if (g_aquarium->env.day_night_cycle > 1.0) {
        g_aquarium->env.day_night_cycle -= 1.0;
    }
    last_update = now;
    
    float angle = g_aquarium->env.day_night_cycle * 2 * M_PI;
    float light_factor = (sin(angle - M_PI/2) + 1) / 2;
    g_aquarium->env.stats.light_level = 20 + light_factor * 80;
}

void update_water_quality(void) {
    if (!g_aquarium) return;
    
    int fish_count = count_alive_fish();
    float fish_density = fish_count / (float)(g_aquarium->width * g_aquarium->height / 10000);
    
    g_aquarium->env.stats.water_quality -= WATER_QUALITY_DECAY * fish_density;
    
    Plant *plant = g_aquarium->env.plant_list;
    while (plant) {
        if (plant->is_alive) {
            g_aquarium->env.stats.water_quality += 0.002 * plant->growth;
        }
        plant = plant->next;
    }
    
    g_aquarium->env.stats.water_quality = clamp(g_aquarium->env.stats.water_quality, 0, 100);
    
    if (g_aquarium->env.stats.water_quality < 30) {
        Fish *fish = g_aquarium->fish_list;
        while (fish) {
            if (fish->is_alive) {
                fish->health -= 0.1;
            }
            fish = fish->next;
        }
    }
}

void update_ecosystem_stats(void) {
    if (!g_aquarium) return;
    
    int predator_count = 0, prey_count = 0;
    Fish *fish = g_aquarium->fish_list;
    
    while (fish) {
        if (fish->is_alive) {
            if (fish->type == TYPE_PREDATOR) predator_count++;
            else if (fish->type == TYPE_PREY) prey_count++;
        }
        fish = fish->next;
    }
    
    g_aquarium->env.stats.total_predators = predator_count;
    g_aquarium->env.stats.total_prey = prey_count;
    g_aquarium->env.stats.biodiversity_index = (float)(predator_count + prey_count) / 
                                                 (1 + abs(predator_count - prey_count));
    
    if (g_aquarium->total_fish_created > 0) {
        g_aquarium->env.stats.birth_rate = (float)g_aquarium->total_births / g_aquarium->total_fish_created;
        g_aquarium->env.stats.death_rate = (float)g_aquarium->total_fish_dead / g_aquarium->total_fish_created;
    }
    
    int fish_count = count_alive_fish();
    if (fish_count > 0) {
        g_aquarium->env.stats.predation_rate = (float)g_aquarium->total_eats / fish_count / 60;
    }
}

void update_environment(void) {
    if (!g_aquarium) return;
    
    update_weather();
    update_day_night_cycle();
    update_water_quality();
    update_particles();
    update_ecosystem_stats();
    
    g_aquarium->env.wave_offset += 0.02f;
    
    if (rand() % 400 == 0) {
        float x = rand() % g_aquarium->width;
        float y = rand() % g_aquarium->height;
        spawn_food_at(x, y, 30 + rand() % 50);
    }
}

void spawn_food_at(float x, float y, float energy) {
    if (!g_aquarium) return;
    
    Food *food = malloc(sizeof(Food));
    food->id = rand();
    food->x = x;
    food->y = y;
    food->energy = energy;
    food->is_alive = 1;
    food->next = g_aquarium->env.food_list;
    g_aquarium->env.food_list = food;
}

void spawn_plant(float x, float y, const char *species) {
    if (!g_aquarium) return;
    
    Plant *plant = malloc(sizeof(Plant));
    plant->id = g_aquarium->next_plant_id++;
    plant->x = x;
    plant->y = y;
    plant->size = 20 + rand() % 40;
    plant->growth = 0.5f;
    plant->species = g_strdup(species);
    plant->is_alive = 1;
    plant->next = g_aquarium->env.plant_list;
    g_aquarium->env.plant_list = plant;
}

void spawn_decoration(float x, float y, const char *type) {
    if (!g_aquarium) return;
    
    Decoration *dec = malloc(sizeof(Decoration));
    dec->id = g_aquarium->next_decoration_id++;
    dec->x = x;
    dec->y = y;
    dec->type = g_strdup(type);
    dec->next = g_aquarium->env.decoration_list;
    g_aquarium->env.decoration_list = dec;
}

// ============================================================================
// FISH MANAGEMENT
// ============================================================================

void load_fish_image(Fish *fish, const char *image_path) {
    GdkPixbuf *original = NULL;
    
    if (image_path && g_file_test(image_path, G_FILE_TEST_EXISTS)) {
        GError *error = NULL;
        original = gdk_pixbuf_new_from_file(image_path, &error);
        if (error) {
            g_printerr("Error loading image: %s\n", error->message);
            g_error_free(error);
            original = NULL;
        }
    }
    
    if (!original) {
        int size = (int)fish->size;
        original = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, size, size);
        
        guint32 color;
        if (fish->type == TYPE_PREDATOR) {
            color = 0xFF4444FF;
        } else if (fish->diet == DIET_HERBIVORE) {
            color = 0x44FF44FF;
        } else if (fish->diet == DIET_CARNIVORE) {
            color = 0xFF8844FF;
        } else {
            color = 0x4488FFFF;
        }
        gdk_pixbuf_fill(original, color);
        
        // Draw eye
        cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
        cairo_t *cr = cairo_create(surface);
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_arc(cr, size * 0.7, size * 0.35, size * 0.07, 0, 2 * M_PI);
        cairo_fill(cr);
        cairo_set_source_rgb(cr, 0, 0, 0);
        cairo_arc(cr, size * 0.72, size * 0.33, size * 0.04, 0, 2 * M_PI);
        cairo_fill(cr);
        cairo_destroy(cr);
        
        GdkPixbuf *eye = gdk_pixbuf_get_from_surface(surface, 0, 0, size, size);
        gdk_pixbuf_composite(eye, original, 0, 0, size, size, 0, 0, 1, 1, GDK_INTERP_BILINEAR, 255);
        g_object_unref(eye);
        cairo_surface_destroy(surface);
    }
    
    int target_w = (int)fish->size;
    int target_h = (int)(fish->size * 0.6);
    GdkPixbuf *scaled = gdk_pixbuf_scale_simple(original, target_w, target_h, GDK_INTERP_BILINEAR);
    
    if (fish->image_left) g_object_unref(fish->image_left);
    if (fish->image_right) g_object_unref(fish->image_right);
    
    fish->image_right = scaled;
    fish->image_left = gdk_pixbuf_flip(scaled, TRUE);
    g_object_ref(fish->image_left);
    
    g_object_unref(original);
}

Fish *create_fish(const char *species, const char *image_path, float x, float y,
                  float size, float speed, FishType type, DietType diet,
                  Gender gender, FishDirection image_facing) {
    Fish *fish = malloc(sizeof(Fish));
    memset(fish, 0, sizeof(Fish));
    
    fish->id = g_aquarium->next_fish_id++;
    fish->species = g_strdup(species);
    fish->image_path = image_path ? g_strdup(image_path) : NULL;
    fish->x = x;
    fish->y = y;
    fish->size = size;
    fish->speed = speed;
    fish->type = type;
    fish->diet = diet;
    fish->gender = gender;
    fish->image_facing = image_facing;
    fish->direction = image_facing;
    fish->is_alive = 1;
    fish->health = 100.0;
    fish->hunger = 20.0;
    fish->energy = 80.0;
    fish->age = 0;
    fish->stress_level = 0.3f;
    fish->reproduction_timer = 0;
    fish->status = STATUS_ALIVE;
    fish->group = NULL;
    fish->is_leader = 0;
    fish->leader_order = -1;
    fish->current_goal = GOAL_IDLE;
    fish->goal_timer = 0;
    
    if (image_facing == DIRECTION_RIGHT) {
        fish->vx = speed;
        fish->target_vx = speed;
    } else {
        fish->vx = -speed;
        fish->target_vx = -speed;
    }
    fish->vy = ((rand() % 100) - 50) / 50.0 * speed * 0.3;
    fish->target_vy = fish->vy;
    
    load_fish_image(fish, image_path);
    
    g_aquarium->total_fish_created++;
    return fish;
}

void add_fish(Fish *fish) {
    fish->next = g_aquarium->fish_list;
    if (g_aquarium->fish_list) {
        g_aquarium->fish_list->prev = fish;
    }
    g_aquarium->fish_list = fish;
    update_ui_info();
}

void remove_fish(Fish *fish) {
    if (!fish->is_alive) return;
    
    if (fish->group) {
        remove_fish_from_group(fish);
    }
    
    if (fish->prev) {
        fish->prev->next = fish->next;
    } else {
        g_aquarium->fish_list = fish->next;
    }
    if (fish->next) {
        fish->next->prev = fish->prev;
    }
    
    fish->is_alive = 0;
    g_aquarium->total_fish_dead++;
    update_ui_info();
    
    if (g_aquarium->selected_fish == fish) {
        g_aquarium->selected_fish = NULL;
    }
}

// ============================================================================
// HEALTH AND BEHAVIOR
// ============================================================================

void update_fish_health(Fish *fish) {
    if (!fish->is_alive) return;
    
    fish->age += 0.005f * g_aquarium->simulation_speed;
    fish->hunger += 0.01f * g_aquarium->simulation_speed;
    fish->energy -= 0.008f * g_aquarium->simulation_speed;
    
    if (fish->hunger > 80) {
        fish->health -= 0.3f * g_aquarium->simulation_speed;
    } else if (fish->energy < 20) {
        fish->health -= 0.2f * g_aquarium->simulation_speed;
    } else if (fish->stress_level > 0.8f) {
        fish->health -= 0.15f * g_aquarium->simulation_speed;
    } else {
        fish->health += 0.05f * g_aquarium->simulation_speed;
        if (fish->health > 100) fish->health = 100;
    }
    
    if (fish->health <= 0 || fish->hunger >= 100 || fish->age > 100) {
        fish_die(fish);
    } else if (fish->health < 30) {
        fish->status = STATUS_SICK;
    } else if (fish->hunger > 70) {
        fish->status = STATUS_HUNGRY;
    } else {
        fish->status = STATUS_ALIVE;
    }
}

void update_stress_level(Fish *fish) {
    if (!fish->is_alive) return;
    
    Fish *predator = find_nearest_predator(fish);
    if (predator) {
        float dist = wrap_distance(fish, predator);
        if (dist < 100) {
            fish->stress_level += 0.01f * (1 - dist/100);
        }
    }
    
    if (fish->group && fish->group->member_count > 3) {
        fish->stress_level -= 0.005f;
    }
    
    if (fish->hunger > 70) {
        fish->stress_level += 0.005f;
    }
    
    fish->stress_level = clamp(fish->stress_level, 0, 1);
    
    if (fish->stress_level > 0.8f) {
        fish->health -= 0.05f;
    }
}

void fish_die(Fish *fish) {
    if (!fish->is_alive) return;
    
    fish->is_alive = 0;
    fish->status = STATUS_DEAD;
    
    if (fish->group) {
        remove_fish_from_group(fish);
    }
    
    g_aquarium->total_fish_dead++;
    
    for (int i = 0; i < 5; i++) {
        generate_particle(fish->x + (rand() % 40 - 20), 
                         fish->y + (rand() % 40 - 20), 
                         PARTICLE_FOOD);
    }
    
    if (g_aquarium->selected_fish == fish) {
        g_aquarium->selected_fish = NULL;
    }
    
    update_ui_info();
}

void apply_weather_effects(Fish *fish) {
    if (!g_aquarium) return;
    
    switch (g_aquarium->env.weather.current_weather) {
        case WEATHER_STORM:
            fish->stress_level += 0.002f;
            fish->energy -= 0.002f;
            break;
        case WEATHER_RAINY:
            fish->stress_level += 0.001f;
            break;
        default:
            break;
    }
}

void apply_boundary_wrap(Fish *fish) {
    int margin = (int)fish->size;
    
    if (fish->x + margin < 0) {
        fish->x = g_aquarium->width + margin;
    } else if (fish->x - margin > g_aquarium->width) {
        fish->x = -margin;
    }
    
    if (fish->y + margin < 0) {
        fish->y = g_aquarium->height + margin;
    } else if (fish->y - margin > g_aquarium->height) {
        fish->y = -margin;
    }
}

void update_fish_movement(Fish *fish, float dt) {
    if (!fish->is_alive) return;
    
    // Smooth acceleration
    float inertia = 0.95f;
    fish->vx = fish->vx * inertia + fish->target_vx * (1 - inertia);
    fish->vy = fish->vy * inertia + fish->target_vy * (1 - inertia);
    
    // Speed limits based on health
    float max_speed = fish->speed;
    if (fish->health < 50) max_speed *= 0.7f;
    if (fish->hunger > 70) max_speed *= 0.8f;
    
    float current_speed = sqrt(fish->vx * fish->vx + fish->vy * fish->vy);
    if (current_speed > max_speed) {
        fish->vx = fish->vx / current_speed * max_speed;
        fish->vy = fish->vy / current_speed * max_speed;
    }
    
    // Update position
    fish->x += fish->vx * dt * 60;
    fish->y += fish->vy * dt * 60;
    
    apply_boundary_wrap(fish);
    
    // Update facing direction
    if (fabs(fish->vx) > 0.1f) {
        fish->direction = (fish->vx > 0) ? DIRECTION_RIGHT : DIRECTION_LEFT;
    }
    
    // Random direction changes
    if (rand() % 100 < 2) {
        float angle = ((rand() % 120) - 60) * M_PI / 180.0;
        fish->target_vx = cos(angle) * fish->speed;
        fish->target_vy = sin(angle) * fish->speed * 0.5f;
        
        // Maintain facing preference
        if (fish->image_facing == DIRECTION_RIGHT && fish->target_vx < 0) {
            fish->target_vx = -fish->target_vx;
        } else if (fish->image_facing == DIRECTION_LEFT && fish->target_vx > 0) {
            fish->target_vx = -fish->target_vx;
        }
    }
    
    // Predator hunting behavior
    if (fish->type == TYPE_PREDATOR && fish->hunger > 40) {
        Fish *prey = find_nearest_prey(fish);
        if (prey) {
            float dx = prey->x - fish->x;
            float dy = prey->y - fish->y;
            
            if (fabs(dx) > g_aquarium->width / 2) {
                dx = (dx > 0) ? dx - g_aquarium->width : dx + g_aquarium->width;
            }
            if (fabs(dy) > g_aquarium->height / 2) {
                dy = (dy > 0) ? dy - g_aquarium->height : dy + g_aquarium->height;
            }
            
            float dist = sqrt(dx * dx + dy * dy);
            if (dist < 200) {
                fish->target_vx = (dx / dist) * fish->speed * 1.2f;
                fish->target_vy = (dy / dist) * fish->speed * 0.8f;
            }
        }
    }
    
    // Prey fleeing behavior
    if (fish->type == TYPE_PREY) {
        Fish *predator = find_nearest_predator(fish);
        if (predator) {
            float dx = fish->x - predator->x;
            float dy = fish->y - predator->y;
            
            if (fabs(dx) > g_aquarium->width / 2) {
                dx = (dx > 0) ? dx - g_aquarium->width : dx + g_aquarium->width;
            }
            if (fabs(dy) > g_aquarium->height / 2) {
                dy = (dy > 0) ? dy - g_aquarium->height : dy + g_aquarium->height;
            }
            
            float dist = sqrt(dx * dx + dy * dy);
            if (dist < 150) {
                fish->target_vx = (dx / dist) * fish->speed * 1.5f;
                fish->target_vy = (dy / dist) * fish->speed * 1.2f;
                fish->stress_level += 0.01f;
            }
        }
    }
    
    // Group following behavior
    if (fish->group && !fish->is_leader && fish->group->leader) {
        float dx = fish->group->leader->x - fish->x;
        float dy = fish->group->leader->y - fish->y;
        
        if (fabs(dx) > g_aquarium->width / 2) {
            dx = (dx > 0) ? dx - g_aquarium->width : dx + g_aquarium->width;
        }
        if (fabs(dy) > g_aquarium->height / 2) {
            dy = (dy > 0) ? dy - g_aquarium->height : dy + g_aquarium->height;
        }
        
        float dist = sqrt(dx * dx + dy * dy);
        if (dist > 50) {
            fish->target_vx += dx * 0.02f;
            fish->target_vy += dy * 0.02f;
        }
    }
    
    // Clamp target velocities
    fish->target_vx = clamp(fish->target_vx, -fish->speed * 1.5f, fish->speed * 1.5f);
    fish->target_vy = clamp(fish->target_vy, -fish->speed, fish->speed);
}

void update_fish_behavior(Fish *fish) {
    if (!fish->is_alive) return;
    
    if (fish->goal_timer > 0) {
        fish->goal_timer -= 0.016f;
        if (fish->goal_timer <= 0) {
            fish->current_goal = GOAL_IDLE;
        }
    }
    
    if (fish->energy < 30 && fish->current_goal != GOAL_REST) {
        fish->current_goal = GOAL_REST;
        fish->goal_timer = 5.0f;
    }
    
    if (fish->current_goal == GOAL_REST) {
        fish->energy += 0.02f;
        fish->vx *= 0.98f;
        fish->vy *= 0.98f;
        if (fish->energy > 80) {
            fish->current_goal = GOAL_IDLE;
        }
    }
}

// ============================================================================
// PREDATOR-PREY
// ============================================================================

Fish *find_nearest_prey(Fish *predator) {
    Fish *nearest = NULL;
    float nearest_dist = 200;
    
    Fish *current = g_aquarium->fish_list;
    while (current) {
        if (current->is_alive && current->type == TYPE_PREY && current != predator) {
            float dist = wrap_distance(predator, current);
            if (dist < nearest_dist && current->size < predator->size) {
                nearest_dist = dist;
                nearest = current;
            }
        }
        current = current->next;
    }
    return nearest;
}

Fish *find_nearest_predator(Fish *prey) {
    Fish *nearest = NULL;
    float nearest_dist = 200;
    
    Fish *current = g_aquarium->fish_list;
    while (current) {
        if (current->is_alive && current->type == TYPE_PREDATOR && current != prey) {
            float dist = wrap_distance(prey, current);
            if (dist < nearest_dist) {
                nearest_dist = dist;
                nearest = current;
            }
        }
        current = current->next;
    }
    return nearest;
}

void handle_predation(Fish *predator, Fish *prey) {
    float success = 0.5f;
    
    if (predator->size > prey->size) success += 0.3f;
    if (predator->speed > prey->speed) success += 0.2f;
    success += (predator->hunger / 200.0f);
    
    if ((rand() % 100) / 100.0f < success) {
        predator->hunger -= 40;
        if (predator->hunger < 0) predator->hunger = 0;
        g_aquarium->total_eats++;
        
        generate_particle(prey->x, prey->y, PARTICLE_FOOD);
        generate_particle(prey->x, prey->y, PARTICLE_BUBBLE);
        
        remove_fish(prey);
        update_ui_info();
    } else {
        predator->energy -= 5;
    }
}

void check_predation(void) {
    Fish *current = g_aquarium->fish_list;
    while (current) {
        Fish *next = current->next;
        if (current->is_alive && current->type == TYPE_PREDATOR && current->hunger > 30) {
            Fish *prey = find_nearest_prey(current);
            if (prey && wrap_distance(current, prey) < (current->size + prey->size) / 2) {
                handle_predation(current, prey);
            }
        }
        current = next;
    }
}

// ============================================================================
// BREEDING
// ============================================================================

void attempt_breeding(Fish *male, Fish *female) {
    if (!male->is_alive || !female->is_alive) return;
    if (male->gender != GENDER_MALE || female->gender != GENDER_FEMALE) return;
    if (male->type != female->type) return;
    if (male->health < 60 || female->health < 60) return;
    if (male->reproduction_timer > 0 || female->reproduction_timer > 0) return;
    
    float dist = wrap_distance(male, female);
    
    if (dist < male->size + female->size) {
        male->reproduction_timer = 30.0;
        female->reproduction_timer = 30.0;
        
        float success_chance = 0.3f * (g_aquarium->env.stats.water_quality / 100);
        
        if ((rand() % 100) / 100.0f < success_chance) {
            spawn_baby_fish(male, female);
        }
    }
}

void spawn_baby_fish(Fish *parent1, Fish *parent2) {
    char baby_species[128];
    snprintf(baby_species, sizeof(baby_species), "Baby %s", parent1->species);
    
    float baby_size = parent1->size * 0.4f;
    float baby_speed = parent1->speed * 0.8f;
    
    float x = (parent1->x + parent2->x) / 2;
    float y = (parent1->y + parent2->y) / 2;
    
    Gender baby_gender = (rand() % 2) ? GENDER_MALE : GENDER_FEMALE;
    
    Fish *baby = create_fish(baby_species, NULL, x, y, baby_size, baby_speed,
                             parent1->type, parent1->diet, baby_gender,
                             (rand() % 2) ? DIRECTION_RIGHT : DIRECTION_LEFT);
    
    add_fish(baby);
    g_aquarium->total_births++;
    
    generate_particle(x, y, PARTICLE_BUBBLE);
    generate_particle(x, y, PARTICLE_BUBBLE);
    
    char msg[128];
    snprintf(msg, sizeof(msg), "🎉 New %s born!", parent1->species);
    show_message(msg);
    update_ui_info();
}

void update_reproduction_timers(void) {
    if (!g_aquarium) return;
    
    Fish *fish = g_aquarium->fish_list;
    while (fish) {
        if (fish->is_alive && fish->reproduction_timer > 0) {
            fish->reproduction_timer -= 0.016f;
        }
        fish = fish->next;
    }
}

// ============================================================================
// GROUP MANAGEMENT
// ============================================================================

Group *create_group(const char *name, Fish *leader) {
    Group *group = malloc(sizeof(Group));
    memset(group, 0, sizeof(Group));
    
    group->id = g_aquarium->next_group_id++;
    group->name = g_strdup(name);
    group->leader = leader;
    group->members_head = leader;
    group->members_tail = leader;
    group->member_count = 1;
    group->center_x = leader->x;
    group->center_y = leader->y;
    group->next = NULL;
    
    leader->group = group;
    leader->is_leader = 1;
    leader->leader_order = 0;
    
    group->next = g_aquarium->group_list;
    g_aquarium->group_list = group;
    
    update_ui_info();
    return group;
}

void add_fish_to_group(Group *group, Fish *fish) {
    if (!group || !fish) return;
    if (fish->group) remove_fish_from_group(fish);
    
    if (group->members_tail) {
        group->members_tail->next = fish;
        fish->prev = group->members_tail;
    } else {
        group->members_head = fish;
        fish->prev = NULL;
    }
    group->members_tail = fish;
    fish->next = NULL;
    fish->group = group;
    fish->is_leader = 0;
    fish->leader_order = group->member_count;
    group->member_count++;
    
    update_group_formation(group);
    update_ui_info();
}

void remove_fish_from_group(Fish *fish) {
    if (!fish || !fish->group) return;
    
    Group *group = fish->group;
    
    if (fish->is_leader && group->member_count > 1) {
        promote_next_leader(group);
    }
    
    if (fish->prev) {
        fish->prev->next = fish->next;
    } else {
        group->members_head = fish->next;
    }
    if (fish->next) {
        fish->next->prev = fish->prev;
    } else {
        group->members_tail = fish->prev;
    }
    
    group->member_count--;
    fish->group = NULL;
    fish->is_leader = 0;
    fish->leader_order = -1;
    fish->prev = NULL;
    fish->next = NULL;
    
    Fish *current = group->members_head;
    int order = 0;
    while (current) {
        current->leader_order = order++;
        current = current->next;
    }
    
    if (group->member_count == 0) {
        delete_group(group);
    } else {
        update_group_formation(group);
    }
    
    update_ui_info();
}

void delete_group(Group *group) {
    if (!group) return;
    
    Fish *current = group->members_head;
    while (current) {
        Fish *next = current->next;
        current->group = NULL;
        current->is_leader = 0;
        current->leader_order = -1;
        current = next;
    }
    
    Group *prev = NULL;
    Group *curr = g_aquarium->group_list;
    while (curr) {
        if (curr == group) {
            if (prev) prev->next = curr->next;
            else g_aquarium->group_list = curr->next;
            g_free(group->name);
            free(group);
            break;
        }
        prev = curr;
        curr = curr->next;
    }
    
    update_ui_info();
}

void promote_next_leader(Group *group) {
    if (!group || group->member_count <= 1) return;
    
    Fish *new_leader = group->members_head;
    if (!new_leader) return;
    
    group->leader = new_leader;
    new_leader->is_leader = 1;
    new_leader->leader_order = 0;
    
    Fish *current = new_leader->next;
    int order = 1;
    while (current) {
        current->leader_order = order++;
        current = current->next;
    }
    
    update_group_formation(group);
}

void update_group_formation(Group *group) {
    if (!group || !group->leader) return;
    
    float sum_x = 0, sum_y = 0;
    Fish *current = group->members_head;
    while (current) {
        sum_x += current->x;
        sum_y += current->y;
        current = current->next;
    }
    group->center_x = sum_x / group->member_count;
    group->center_y = sum_y / group->member_count;
    
    current = group->members_head;
    if (current) current = current->next;
    
    int index = 1;
    while (current) {
        float angle = (index * 0.7) * (current->leader_order % 2 == 0 ? 1 : -1);
        float offset_x = sin(angle) * 40;
        float offset_y = cos(angle) * 30 - 15;
        
        float target_x = group->leader->x + offset_x;
        float target_y = group->leader->y + offset_y;
        
        float dx = target_x - current->x;
        float dy = target_y - current->y;
        
        if (fabs(dx) > g_aquarium->width / 2) {
            if (dx > 0) dx -= g_aquarium->width;
            else dx += g_aquarium->width;
        }
        if (fabs(dy) > g_aquarium->height / 2) {
            if (dy > 0) dy -= g_aquarium->height;
            else dy += g_aquarium->height;
        }
        
        float dist = sqrt(dx * dx + dy * dy);
        if (dist > 5) {
            current->target_vx = dx * 0.1;
            current->target_vy = dy * 0.1;
        }
        
        index++;
        current = current->next;
    }
}

// ============================================================================
// DRAWING FUNCTIONS
// ============================================================================

void draw_water_background(cairo_t *cr) {
    int w = g_aquarium->width;
    int h = g_aquarium->height;
    
    float quality_factor = g_aquarium->env.stats.water_quality / 100;
    float r = 0.05f + (1 - quality_factor) * 0.1f;
    float g = 0.10f + quality_factor * 0.2f;
    float b = 0.25f + quality_factor * 0.3f;
    
    cairo_pattern_t *pattern = cairo_pattern_create_linear(0, 0, 0, h);
    cairo_pattern_add_color_stop_rgb(pattern, 0, r, g, b);
    cairo_pattern_add_color_stop_rgb(pattern, 0.5, r*0.8, g*0.8, b*0.8);
    cairo_pattern_add_color_stop_rgb(pattern, 1, r*0.6, g*0.6, b*0.6);
    
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_set_source(cr, pattern);
    cairo_fill(cr);
    cairo_pattern_destroy(pattern);
    
    cairo_set_source_rgb(cr, 0.76, 0.70, 0.50);
    cairo_rectangle(cr, 0, h - 50, w, 50);
    cairo_fill(cr);
}

void draw_waves(cairo_t *cr) {
    cairo_set_source_rgba(cr, 0.3, 0.5, 0.7, 0.3);
    cairo_set_line_width(cr, 2);
    
    for (int y = 50; y < g_aquarium->height; y += 40) {
        cairo_move_to(cr, 0, y + sin(g_aquarium->env.wave_offset + y * 0.02) * 5);
        for (int x = 0; x < g_aquarium->width; x += 20) {
            cairo_line_to(cr, x, y + sin(g_aquarium->env.wave_offset + x * 0.05 + y * 0.02) * 5);
        }
        cairo_stroke(cr);
    }
}

void draw_light_rays(cairo_t *cr) {
    float light_level = g_aquarium->env.stats.light_level / 100;
    cairo_set_source_rgba(cr, 1, 1, 0.8, 0.1 * light_level);
    
    for (int i = 0; i < 10; i++) {
        float angle = -0.3 + sin(get_current_time() * 0.1 + i) * 0.2;
        float x = g_aquarium->width * (i / 10.0f);
        
        cairo_move_to(cr, x, 0);
        cairo_line_to(cr, x + tan(angle) * g_aquarium->height, g_aquarium->height);
        cairo_line_to(cr, x + 40 + tan(angle) * g_aquarium->height, g_aquarium->height);
        cairo_line_to(cr, x + 40, 0);
        cairo_fill(cr);
    }
}

void draw_bubbles(cairo_t *cr) {
    for (int i = 0; i < g_aquarium->env.particle_count; i++) {
        Particle *p = &g_aquarium->env.particles[i];
        if (p->type == PARTICLE_BUBBLE && p->active) {
            float alpha = p->life / p->max_life;
            cairo_set_source_rgba(cr, 0.5, 0.7, 1.0, alpha * 0.5);
            cairo_arc(cr, p->x, p->y, 3 * alpha, 0, 2 * M_PI);
            cairo_fill(cr);
        }
    }
}

void draw_plants(cairo_t *cr) {
    Plant *plant = g_aquarium->env.plant_list;
    while (plant) {
        if (plant->is_alive) {
            cairo_set_source_rgb(cr, 0.2, 0.6, 0.2);
            cairo_set_line_width(cr, 3);
            cairo_move_to(cr, plant->x, plant->y);
            cairo_line_to(cr, plant->x, plant->y - plant->size);
            cairo_stroke(cr);
            
            for (int i = 0; i < 3; i++) {
                float angle = -0.5 + i * 0.5;
                float leaf_x = plant->x + sin(angle) * plant->size * 0.3;
                float leaf_y = plant->y - plant->size * 0.7 + i * plant->size * 0.3;
                cairo_ellipse(cr, leaf_x, leaf_y, plant->size * 0.15, plant->size * 0.3);
                cairo_fill(cr);
            }
        }
        plant = plant->next;
    }
}

void draw_decorations(cairo_t *cr) {
    Decoration *dec = g_aquarium->env.decoration_list;
    while (dec) {
        if (strcmp(dec->type, "rock") == 0) {
            cairo_set_source_rgb(cr, 0.5, 0.4, 0.3);
            cairo_ellipse(cr, dec->x, dec->y, 20, 15);
            cairo_fill(cr);
        } else if (strcmp(dec->type, "coral") == 0) {
            cairo_set_source_rgb(cr, 0.9, 0.3, 0.4);
            for (int i = 0; i < 5; i++) {
                cairo_move_to(cr, dec->x, dec->y);
                cairo_line_to(cr, dec->x + sin(i) * 15, dec->y - 20);
                cairo_line_to(cr, dec->x + sin(i + 0.5) * 10, dec->y - 10);
                cairo_fill(cr);
            }
        }
        dec = dec->next;
    }
}

void draw_fish(cairo_t *cr, Fish *fish) {
    // Shadow
    cairo_set_source_rgba(cr, 0, 0, 0, 0.2);
    cairo_ellipse(cr, fish->x + 3, fish->y + 3, fish->size * 0.8, fish->size * 0.4);
    cairo_fill(cr);
    
    GdkPixbuf *current_image = (fish->direction == DIRECTION_RIGHT) ? 
                                fish->image_right : fish->image_left;
    
    if (current_image) {
        int img_w = gdk_pixbuf_get_width(current_image);
        int img_h = gdk_pixbuf_get_height(current_image);
        float draw_x = fish->x - img_w / 2;
        float draw_y = fish->y - img_h / 2;
        
        // Selection highlight
        if (g_aquarium->selected_fish == fish) {
            cairo_set_source_rgba(cr, 1, 1, 0, 0.3);
            cairo_arc(cr, fish->x, fish->y, fish->size + 5, 0, 2 * M_PI);
            cairo_fill(cr);
        }
        
        // Stress indicator
        if (fish->stress_level > 0.7f) {
            cairo_set_source_rgba(cr, 0.8, 0.3, 0.3, 0.3);
            cairo_arc(cr, fish->x, fish->y, fish->size, 0, 2 * M_PI);
            cairo_fill(cr);
        }
        
        gdk_cairo_set_source_pixbuf(cr, current_image, draw_x, draw_y);
        cairo_paint(cr);
        
        // Health bar
        float bar_width = fish->size;
        float bar_height = 5;
        float bar_x = fish->x - bar_width / 2;
        float bar_y = fish->y - fish->size / 2 - 10;
        
        cairo_set_source_rgba(cr, 0, 0, 0, 0.5);
        cairo_rectangle(cr, bar_x, bar_y, bar_width, bar_height);
        cairo_fill(cr);
        
        if (fish->health < 30) cairo_set_source_rgb(cr, 0.9, 0.2, 0.2);
        else if (fish->health < 60) cairo_set_source_rgb(cr, 0.9, 0.6, 0.2);
        else cairo_set_source_rgb(cr, 0.2, 0.8, 0.2);
        cairo_rectangle(cr, bar_x, bar_y, bar_width * (fish->health / 100), bar_height);
        cairo_fill(cr);
        
        // Leader crown
        if (fish->is_leader && fish->group && fish->group->member_count > 1) {
            cairo_set_source_rgb(cr, 1, 0.85, 0);
            cairo_move_to(cr, fish->x - 8, fish->y - fish->size / 2 - 8);
            cairo_line_to(cr, fish->x, fish->y - fish->size / 2 - 18);
            cairo_line_to(cr, fish->x + 8, fish->y - fish->size / 2 - 8);
            cairo_fill(cr);
        }
        
        // Gender indicator
        if (fish->gender == GENDER_MALE) {
            cairo_set_source_rgb(cr, 0.3, 0.5, 1);
            cairo_arc(cr, fish->x - img_w / 2 - 5, fish->y - img_h / 2 + 5, 3, 0, 2 * M_PI);
            cairo_fill(cr);
        } else {
            cairo_set_source_rgb(cr, 1, 0.4, 0.7);
            cairo_ellipse(cr, fish->x - img_w / 2 - 5, fish->y - img_h / 2 + 5, 3, 4);
            cairo_fill(cr);
        }
    }
}

void draw_stats_panel(cairo_t *cr) {
    cairo_set_source_rgba(cr, 0, 0, 0, 0.75);
    cairo_round_rectangle(cr, 10, 10, 260, 140, 8);
    cairo_fill(cr);
    
    cairo_set_source_rgb(cr, 0.3, 0.8, 1);
    cairo_set_font_size(cr, 12);
    cairo_move_to(cr, 20, 30);
    cairo_show_text(cr, "AQUARIUM STATS");
    
    cairo_set_source_rgba(cr, 1, 1, 1, 0.8);
    cairo_set_font_size(cr, 10);
    
    char line[128];
    cairo_move_to(cr, 20, 50);
    snprintf(line, sizeof(line), "Fish: %d", count_alive_fish());
    cairo_show_text(cr, line);
    
    cairo_move_to(cr, 20, 68);
    snprintf(line, sizeof(line), "Born: %d | Dead: %d", 
             g_aquarium->total_births, g_aquarium->total_fish_dead);
    cairo_show_text(cr, line);
    
    cairo_move_to(cr, 20, 86);
    snprintf(line, sizeof(line), "Eats: %d", g_aquarium->total_eats);
    cairo_show_text(cr, line);
    
    cairo_move_to(cr, 20, 104);
    snprintf(line, sizeof(line), "Status: %s", g_aquarium->paused ? "PAUSED" : "RUNNING");
    cairo_show_text(cr, line);
    
    cairo_move_to(cr, 20, 122);
    snprintf(line, sizeof(line), "Speed: %.1fx", g_aquarium->simulation_speed);
    cairo_show_text(cr, line);
    
    if (g_aquarium->selected_fish) {
        cairo_set_source_rgb(cr, 0.3, 0.8, 1);
        cairo_move_to(cr, 20, 145);
        snprintf(line, sizeof(line), "Selected: %s", g_aquarium->selected_fish->species);
        cairo_show_text(cr, line);
    }
}

void draw_graph_panel(cairo_t *cr) {
    if (!g_aquarium->show_stats_graph) return;
    
    int panel_x = g_aquarium->width - 300;
    int panel_y = 10;
    int panel_w = 290;
    int panel_h = 180;
    
    cairo_set_source_rgba(cr, 0, 0, 0, 0.85);
    cairo_round_rectangle(cr, panel_x, panel_y, panel_w, panel_h, 10);
    cairo_fill(cr);
    
    cairo_set_source_rgb(cr, 0.3, 0.8, 1);
    cairo_set_font_size(cr, 10);
    cairo_move_to(cr, panel_x + 10, panel_y + 20);
    cairo_show_text(cr, "ECOSYSTEM METRICS");
    
    int bar_width = 200;
    cairo_set_source_rgb(cr, 0.5, 0.5, 0.5);
    cairo_rectangle(cr, panel_x + 10, panel_y + 40, bar_width, 10);
    cairo_fill(cr);
    
    if (g_aquarium->env.stats.water_quality > 70)
        cairo_set_source_rgb(cr, 0.2, 0.8, 0.2);
    else if (g_aquarium->env.stats.water_quality > 40)
        cairo_set_source_rgb(cr, 0.9, 0.6, 0.2);
    else
        cairo_set_source_rgb(cr, 0.9, 0.2, 0.2);
    
    cairo_rectangle(cr, panel_x + 10, panel_y + 40, 
                    bar_width * (g_aquarium->env.stats.water_quality / 100), 10);
    cairo_fill(cr);
    
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_set_font_size(cr, 9);
    cairo_move_to(cr, panel_x + 10, panel_y + 58);
    char quality_text[64];
    snprintf(quality_text, sizeof(quality_text), "Water: %.1f%%", g_aquarium->env.stats.water_quality);
    cairo_show_text(cr, quality_text);
    
    cairo_move_to(cr, panel_x + 10, panel_y + 75);
    char temp_text[64];
    snprintf(temp_text, sizeof(temp_text), "Temp: %.1f°C", g_aquarium->env.stats.temperature);
    cairo_show_text(cr, temp_text);
    
    cairo_move_to(cr, panel_x + 10, panel_y + 92);
    char light_text[64];
    snprintf(light_text, sizeof(light_text), "Light: %.0f%%", g_aquarium->env.stats.light_level);
    cairo_show_text(cr, light_text);
    
    cairo_move_to(cr, panel_x + 10, panel_y + 109);
    char pred_text[64];
    snprintf(pred_text, sizeof(pred_text), "Predators: %d | Prey: %d", 
             g_aquarium->env.stats.total_predators,
             g_aquarium->env.stats.total_prey);
    cairo_show_text(cr, pred_text);
    
    cairo_move_to(cr, panel_x + 10, panel_y + 126);
    char rates_text[64];
    snprintf(rates_text, sizeof(rates_text), "Birth: %.2f | Death: %.2f",
             g_aquarium->env.stats.birth_rate * 60,
             g_aquarium->env.stats.death_rate * 60);
    cairo_show_text(cr, rates_text);
}

void draw_weather_effects(cairo_t *cr) {
    if (g_aquarium->env.weather.current_weather == WEATHER_RAINY ||
        g_aquarium->env.weather.current_weather == WEATHER_STORM) {
        
        cairo_set_source_rgba(cr, 0.5, 0.6, 0.8, 0.3);
        cairo_set_line_width(cr, 1);
        
        for (int i = 0; i < 80; i++) {
            float t = get_current_time();
            float x = fmod(t * 50 + i * 37, g_aquarium->width);
            float y = fmod(t * 100 + i * 53, g_aquarium->height);
            cairo_move_to(cr, x, y);
            cairo_line_to(cr, x - 2, y + 8);
            cairo_stroke(cr);
        }
    }
}

void draw_ecosystem_panel(cairo_t *cr) {
    int panel_x = 10;
    int panel_y = g_aquarium->height - 100;
    int panel_w = 230;
    int panel_h = 90;
    
    cairo_set_source_rgba(cr, 0, 0, 0, 0.75);
    cairo_round_rectangle(cr, panel_x, panel_y, panel_w, panel_h, 8);
    cairo_fill(cr);
    
    cairo_set_source_rgb(cr, 0.3, 0.8, 1);
    cairo_set_font_size(cr, 9);
    cairo_move_to(cr, panel_x + 8, panel_y + 18);
    cairo_show_text(cr, "POPULATION DYNAMICS");
    
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_set_font_size(cr, 9);
    
    char text[128];
    cairo_move_to(cr, panel_x + 8, panel_y + 35);
    snprintf(text, sizeof(text), "Predators: %d", g_aquarium->env.stats.total_predators);
    cairo_show_text(cr, text);
    
    cairo_move_to(cr, panel_x + 8, panel_y + 50);
    snprintf(text, sizeof(text), "Prey: %d", g_aquarium->env.stats.total_prey);
    cairo_show_text(cr, text);
    
    cairo_move_to(cr, panel_x + 8, panel_y + 65);
    snprintf(text, sizeof(text), "Biodiversity: %.2f", g_aquarium->env.stats.biodiversity_index);
    cairo_show_text(cr, text);
}

void draw_help_overlay(cairo_t *cr) {
    if (!g_aquarium->show_help) return;
    
    cairo_set_source_rgba(cr, 0, 0, 0, 0.85);
    cairo_rectangle(cr, 0, 0, g_aquarium->width, g_aquarium->height);
    cairo_fill(cr);
    
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_set_font_size(cr, 10);
    
    const char *help[] = {
        "AQUARIUM SIMULATOR CONTROLS",
        "══════════════════════════════════════",
        "",
        "FISH:",
        "   • 'Add Fish' - Create new fish with custom settings",
        "   • 'Delete' - Remove selected fish",
        "   • 'Clear All' - Reset simulation",
        "",
        "GROUPS:",
        "   • 'Create Group' - Form school (selected fish = leader)",
        "   • 'Add to Group' - Add selected fish to group",
        "   • 'Remove from Group' - Remove fish from its group",
        "",
        "VIEW:",
        "   • 'Grid' - Toggle coordinate grid",
        "   • 'Graphs' - Toggle statistics graphs",
        "   • 'Camera Follow' - Follow selected fish",
        "   • 'Speed' - Adjust simulation speed",
        "",
        "KEYBOARD:",
        "   • SPACE - Pause/Resume  • G - Toggle grid",
        "   • H - Hide/Show help    • C - Clear all",
        "   • ESC - Clear selection",
        "",
        "══════════════════════════════════════",
        NULL};
    
    int y = 50;
    for (int i = 0; help[i] != NULL; i++) {
        cairo_move_to(cr, 50, y);
        cairo_show_text(cr, help[i]);
        y += 22;
    }
}

void draw_grid(cairo_t *cr) {
    if (!g_aquarium->show_grid) return;
    
    cairo_set_source_rgba(cr, 1, 1, 1, 0.1);
    cairo_set_line_width(cr, 1);
    
    for (int x = 0; x < g_aquarium->width; x += 50) {
        cairo_move_to(cr, x, 0);
        cairo_line_to(cr, x, g_aquarium->height);
        cairo_stroke(cr);
    }
    
    for (int y = 0; y < g_aquarium->height; y += 50) {
        cairo_move_to(cr, 0, y);
        cairo_line_to(cr, g_aquarium->width, y);
        cairo_stroke(cr);
    }
}

gboolean draw_callback(GtkWidget *widget, cairo_t *cr, gpointer data) {
    (void)widget;
    (void)data;
    if (!g_aquarium) return FALSE;
    
    GtkAllocation alloc;
    gtk_widget_get_allocation(widget, &alloc);
    g_aquarium->width = alloc.width;
    g_aquarium->height = alloc.height;
    
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_GOOD);
    
    draw_water_background(cr);
    draw_light_rays(cr);
    draw_decorations(cr);
    draw_plants(cr);
    draw_waves(cr);
    draw_grid(cr);
    
    Fish *current = g_aquarium->fish_list;
    while (current) {
        if (current->is_alive) {
            draw_fish(cr, current);
        }
        current = current->next;
    }
    
    draw_bubbles(cr);
    draw_weather_effects(cr);
    draw_stats_panel(cr);
    draw_graph_panel(cr);
    draw_ecosystem_panel(cr);
    draw_help_overlay(cr);
    
    return FALSE;
}

// ============================================================================
// SIMULATION UPDATE
// ============================================================================

void update_simulation(void) {
    static long long last_time = 0;
    long long current_time = g_get_real_time();
    
    float dt = (current_time - last_time) / 1000000.0;
    if (dt > 0.05) dt = 0.033;
    if (dt <= 0) dt = 0.016;
    
    dt *= g_aquarium->simulation_speed;
    last_time = current_time;
    
    if (g_aquarium->paused) return;
    
    update_environment();
    
    Fish *current = g_aquarium->fish_list;
    while (current) {
        Fish *next = current->next;
        if (current->is_alive) {
            update_fish_health(current);
            update_stress_level(current);
            apply_weather_effects(current);
            update_fish_behavior(current);
            update_fish_movement(current, dt);
        }
        current = next;
    }
    
    Group *group = g_aquarium->group_list;
    while (group) {
        update_group_formation(group);
        group = group->next;
    }
    
    check_predation();
    
    current = g_aquarium->fish_list;
    while (current) {
        Fish *next = current->next;
        if (current->is_alive && current->gender == GENDER_MALE) {
            Fish *female = g_aquarium->fish_list;
            while (female) {
                if (female->is_alive && female->gender == GENDER_FEMALE &&
                    female->type == current->type && female != current) {
                    attempt_breeding(current, female);
                }
                female = female->next;
            }
        }
        current = next;
    }
    
    update_reproduction_timers();
    update_ui_info();
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

gboolean animation_tick(gpointer data) {
    (void)data;
    if (g_aquarium && g_aquarium->is_running) {
        update_simulation();
    }
    return G_SOURCE_CONTINUE;
}

// ============================================================================
// UI CALLBACKS
// ============================================================================

void on_fish_selected(Fish *fish) {
    g_aquarium->selected_fish = fish;
    update_ui_info();
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

gboolean on_mouse_click(GtkWidget *widget, GdkEventButton *event, gpointer data) {
    (void)widget;
    (void)data;
    
    if (event->button == 1) {
        Fish *current = g_aquarium->fish_list;
        Fish *closest = NULL;
        float min_dist = 30;
        
        while (current) {
            if (current->is_alive) {
                float dx = current->x - event->x;
                float dy = current->y - event->y;
                float dist = sqrt(dx * dx + dy * dy);
                if (dist < min_dist) {
                    min_dist = dist;
                    closest = current;
                }
            }
            current = current->next;
        }
        on_fish_selected(closest);
    }
    return FALSE;
}

gboolean on_key_press(GtkWidget *widget, GdkEventKey *event, gpointer data) {
    (void)widget;
    (void)data;
    
    switch (event->keyval) {
        case GDK_KEY_space:
            g_aquarium->paused = !g_aquarium->paused;
            show_message(g_aquarium->paused ? "⏸ Paused" : "▶ Resumed");
            return TRUE;
        case GDK_KEY_g:
        case GDK_KEY_G:
            g_aquarium->show_grid = !g_aquarium->show_grid;
            gtk_widget_queue_draw(g_aquarium->drawing_area);
            return TRUE;
        case GDK_KEY_h:
        case GDK_KEY_H:
            g_aquarium->show_help = !g_aquarium->show_help;
            gtk_widget_queue_draw(g_aquarium->drawing_area);
            return TRUE;
        case GDK_KEY_c:
        case GDK_KEY_C:
            on_clear_simulation(NULL, NULL);
            return TRUE;
        case GDK_KEY_Escape:
            g_aquarium->selected_fish = NULL;
            update_ui_info();
            gtk_widget_queue_draw(g_aquarium->drawing_area);
            return TRUE;
        default:
            break;
    }
    return FALSE;
}

void on_add_fish_clicked(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    show_create_fish_dialog();
}

void on_add_plant_clicked(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    float x = rand() % g_aquarium->width;
    float y = g_aquarium->height - 50 - (rand() % 100);
    spawn_plant(x, y, "Seaweed");
    show_message("🌿 Plant added!");
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

void on_add_decoration_clicked(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    float x = rand() % g_aquarium->width;
    float y = g_aquarium->height - 40 - (rand() % 60);
    const char *types[] = {"rock", "coral"};
    spawn_decoration(x, y, types[rand() % 2]);
    show_message("🏺 Decoration added!");
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

void on_create_group_clicked(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    if (!g_aquarium->selected_fish) {
        show_message("Please select a fish to be the leader first!");
        return;
    }
    if (g_aquarium->selected_fish->group) {
        show_message("Fish is already in a group!");
        return;
    }
    create_group("School", g_aquarium->selected_fish);
    show_message("✅ Group created!");
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

void on_add_to_group_clicked(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    if (!g_aquarium->selected_fish) {
        show_message("Select a fish first!");
        return;
    }
    if (!g_aquarium->group_list) {
        show_message("No groups available! Create a group first.");
        return;
    }
    if (g_aquarium->selected_fish->group) {
        show_message("Fish already in a group!");
        return;
    }
    add_fish_to_group(g_aquarium->group_list, g_aquarium->selected_fish);
    show_message("✅ Fish added to group!");
}

void on_remove_from_group_clicked(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    if (!g_aquarium->selected_fish || !g_aquarium->selected_fish->group) {
        show_message("Selected fish is not in a group!");
        return;
    }
    remove_fish_from_group(g_aquarium->selected_fish);
    show_message("✅ Fish removed from group!");
}

void on_delete_group_clicked(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    if (!g_aquarium->group_list) {
        show_message("No groups to delete!");
        return;
    }
    delete_group(g_aquarium->group_list);
    show_message("✅ Group deleted!");
}

void on_delete_fish_clicked(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    if (!g_aquarium->selected_fish) {
        show_message("Select a fish to delete!");
        return;
    }
    remove_fish(g_aquarium->selected_fish);
    g_aquarium->selected_fish = NULL;
    show_message("✅ Fish deleted!");
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

void on_view_group_clicked(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    if (!g_aquarium->selected_fish || !g_aquarium->selected_fish->group) {
        show_message("Selected fish is not in a group!");
        return;
    }
    Group *group = g_aquarium->selected_fish->group;
    char msg[512];
    snprintf(msg, sizeof(msg),
             "📊 GROUP INFO\n\nName: %s\nLeader: %s\nMembers: %d",
             group->name, group->leader->species, group->member_count);
    show_message(msg);
}

void on_toggle_help(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    g_aquarium->show_help = !g_aquarium->show_help;
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

void on_toggle_grid(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    g_aquarium->show_grid = !g_aquarium->show_grid;
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

void on_toggle_stats_graph(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    g_aquarium->show_stats_graph = !g_aquarium->show_stats_graph;
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

void on_toggle_camera_follow(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    g_aquarium->camera_follow = !g_aquarium->camera_follow;
    show_message(g_aquarium->camera_follow ? "Camera follow enabled" : "Camera follow disabled");
}

void on_clear_simulation(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    
    Fish *current = g_aquarium->fish_list;
    while (current) {
        Fish *next = current->next;
        g_free(current->species);
        if (current->image_path) g_free(current->image_path);
        if (current->image_left) g_object_unref(current->image_left);
        if (current->image_right) g_object_unref(current->image_right);
        g_free(current);
        current = next;
    }
    
    Group *group = g_aquarium->group_list;
    while (group) {
        Group *next = group->next;
        g_free(group->name);
        free(group);
        group = next;
    }
    
    Plant *plant = g_aquarium->env.plant_list;
    while (plant) {
        Plant *next = plant->next;
        g_free(plant->species);
        free(plant);
        plant = next;
    }
    
    Decoration *dec = g_aquarium->env.decoration_list;
    while (dec) {
        Decoration *next = dec->next;
        g_free(dec->type);
        free(dec);
        dec = next;
    }
    
    g_aquarium->fish_list = NULL;
    g_aquarium->group_list = NULL;
    g_aquarium->env.plant_list = NULL;
    g_aquarium->env.decoration_list = NULL;
    g_aquarium->selected_fish = NULL;
    g_aquarium->next_fish_id = 1;
    g_aquarium->next_group_id = 1;
    g_aquarium->next_plant_id = 1;
    g_aquarium->next_decoration_id = 1;
    g_aquarium->total_fish_created = 0;
    g_aquarium->total_fish_dead = 0;
    g_aquarium->total_eats = 0;
    g_aquarium->total_births = 0;
    g_aquarium->env.particle_count = 0;
    
    show_message("✅ Simulation cleared!");
    update_ui_info();
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

void on_adjust_speed(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Simulation Speed", NULL, GTK_DIALOG_MODAL,
                        "_Cancel", GTK_RESPONSE_CANCEL, "_Set", GTK_RESPONSE_ACCEPT, NULL);
    
    GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.5, 2.0, 0.1);
    gtk_range_set_value(GTK_RANGE(scale), g_aquarium->simulation_speed);
    gtk_scale_set_digits(GTK_SCALE(scale), 1);
    
    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), scale);
    gtk_widget_show_all(dialog);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        g_aquarium->simulation_speed = gtk_range_get_value(GTK_RANGE(scale));
        char msg[64];
        snprintf(msg, sizeof(msg), "⚡ Speed: %.1fx", g_aquarium->simulation_speed);
        show_message(msg);
    }
    gtk_widget_destroy(dialog);
}

void on_weather_change(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Change Weather", NULL, GTK_DIALOG_MODAL,
                        "_Cancel", GTK_RESPONSE_CANCEL, "_Change", GTK_RESPONSE_ACCEPT, NULL);
    
    GtkWidget *combo = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "☀ Sunny");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "⛅ Cloudy");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "🌧 Rainy");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "⚡ Storm");
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo), g_aquarium->env.weather.current_weather);
    
    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), combo);
    gtk_widget_show_all(dialog);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        g_aquarium->env.weather.current_weather = gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
        show_message("🌤 Weather changed!");
    }
    gtk_widget_destroy(dialog);
}

void on_save_html_clicked(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Save Session", NULL,
                          GTK_FILE_CHOOSER_ACTION_SAVE,
                          "_Cancel", GTK_RESPONSE_CANCEL,
                          "_Save", GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dialog), "aquarium_session.html");
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        save_aquarium_as_html(filename);
        g_free(filename);
    }
    gtk_widget_destroy(dialog);
}

void on_load_html_clicked(GtkWidget *widget, gpointer data) {
    (void)widget;
    (void)data;
    
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Load Session", NULL,
                          GTK_FILE_CHOOSER_ACTION_OPEN,
                          "_Cancel", GTK_RESPONSE_CANCEL,
                          "_Load", GTK_RESPONSE_ACCEPT, NULL);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        load_aquarium_from_html(filename);
        g_free(filename);
    }
    gtk_widget_destroy(dialog);
}

char* extract_tag_content(const char *html, const char *tag, const char *end_boundary) {
    char search_tag[256], end_tag[256];
    snprintf(search_tag, sizeof(search_tag), "<%s>", tag);
    snprintf(end_tag, sizeof(end_tag), "</%s>", tag);
    
    char *start = strstr(html, search_tag);
    if (!start || (end_boundary && start > end_boundary)) return NULL;
    
    start += strlen(search_tag);
    char *end = strstr(start, end_tag);
    if (!end || (end_boundary && end > end_boundary)) return NULL;
    
    int len = end - start;
    char *result = malloc(len + 1);
    if (result) {
        strncpy(result, start, len);
        result[len] = '\0';
    }
    return result;
}

void save_aquarium_as_html(const char *filename) {
    FILE *file = fopen(filename, "w");
    if (!file) {
        show_message("Cannot create HTML file!");
        return;
    }
    
    fprintf(file, "<!DOCTYPE html>\n<html>\n<head><meta charset=\"UTF-8\"><title>Aquarium Session</title></head>\n<body>\n");
    fprintf(file, "<window width=\"%d\" height=\"%d\">\n", g_aquarium->width, g_aquarium->height);
    fprintf(file, "<metadata>\n");
    fprintf(file, "<total_fish_created>%d</total_fish_created>\n", g_aquarium->total_fish_created);
    fprintf(file, "<total_fish_dead>%d</total_fish_dead>\n", g_aquarium->total_fish_dead);
    fprintf(file, "<total_eats>%d</total_eats>\n", g_aquarium->total_eats);
    fprintf(file, "<total_births>%d</total_births>\n", g_aquarium->total_births);
    fprintf(file, "<next_fish_id>%d</next_fish_id>\n", g_aquarium->next_fish_id);
    fprintf(file, "</metadata>\n");
    fprintf(file, "</window>\n</body>\n</html>\n");
    
    fclose(file);
    show_message("✅ Session saved!");
}

void load_aquarium_from_html(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        show_message("Cannot open HTML file!");
        return;
    }
    
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);
    char *html_content = malloc(file_size + 1);
    fread(html_content, 1, file_size, file);
    html_content[file_size] = '\0';
    fclose(file);
    
    on_clear_simulation(NULL, NULL);
    
    char *metadata = strstr(html_content, "<metadata>");
    char *metadata_end = strstr(html_content, "</metadata>");
    if (metadata && metadata_end) {
        char *total_created = extract_tag_content(metadata, "total_fish_created", metadata_end);
        char *total_dead = extract_tag_content(metadata, "total_fish_dead", metadata_end);
        char *total_eats_val = extract_tag_content(metadata, "total_eats", metadata_end);
        char *total_births = extract_tag_content(metadata, "total_births", metadata_end);
        char *next_fish = extract_tag_content(metadata, "next_fish_id", metadata_end);
        
        if (total_created) g_aquarium->total_fish_created = atoi(total_created);
        if (total_dead) g_aquarium->total_fish_dead = atoi(total_dead);
        if (total_eats_val) g_aquarium->total_eats = atoi(total_eats_val);
        if (total_births) g_aquarium->total_births = atoi(total_births);
        if (next_fish) g_aquarium->next_fish_id = atoi(next_fish);
        
        free(total_created); free(total_dead); free(total_eats_val); 
        free(total_births); free(next_fish);
    }
    
    free(html_content);
    update_ui_info();
    gtk_widget_queue_draw(g_aquarium->drawing_area);
    show_message("✅ Session loaded!");
}

// ============================================================================
// SIDEBAR CREATION
// ============================================================================

GtkWidget* create_sidebar_panel(void) {
    GtkWidget *sidebar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_size_request(sidebar, 220, -1);
    
    // Title
    GtkWidget *title_label = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(title_label), 
                         "<span size='large' weight='bold'>🐠 AQUARIUM</span>");
    gtk_widget_set_margin_top(title_label, 15);
    gtk_widget_set_margin_bottom(title_label, 10);
    gtk_box_pack_start(GTK_BOX(sidebar), title_label, FALSE, FALSE, 0);
    
    // Fish Section
    GtkWidget *fish_btn = gtk_button_new_with_label("🐟 Add Fish");
    g_signal_connect(fish_btn, "clicked", G_CALLBACK(on_add_fish_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), fish_btn, FALSE, FALSE, 5);
    
    GtkWidget *delete_btn = gtk_button_new_with_label("🗑 Delete Fish");
    g_signal_connect(delete_btn, "clicked", G_CALLBACK(on_delete_fish_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), delete_btn, FALSE, FALSE, 5);
    
    GtkWidget *clear_btn = gtk_button_new_with_label("🧹 Clear All");
    g_signal_connect(clear_btn, "clicked", G_CALLBACK(on_clear_simulation), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), clear_btn, FALSE, FALSE, 5);
    
    // Separator
    GtkWidget *sep1 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_pack_start(GTK_BOX(sidebar), sep1, FALSE, FALSE, 10);
    
    // Environment Section
    GtkWidget *plant_btn = gtk_button_new_with_label("🌿 Add Plant");
    g_signal_connect(plant_btn, "clicked", G_CALLBACK(on_add_plant_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), plant_btn, FALSE, FALSE, 5);
    
    GtkWidget *deco_btn = gtk_button_new_with_label("🏺 Add Decoration");
    g_signal_connect(deco_btn, "clicked", G_CALLBACK(on_add_decoration_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), deco_btn, FALSE, FALSE, 5);
    
    GtkWidget *weather_btn = gtk_button_new_with_label("🌤 Change Weather");
    g_signal_connect(weather_btn, "clicked", G_CALLBACK(on_weather_change), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), weather_btn, FALSE, FALSE, 5);
    
    // Separator
    GtkWidget *sep2 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_pack_start(GTK_BOX(sidebar), sep2, FALSE, FALSE, 10);
    
    // Groups Section
    GtkWidget *create_group_btn = gtk_button_new_with_label("👥 Create Group");
    g_signal_connect(create_group_btn, "clicked", G_CALLBACK(on_create_group_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), create_group_btn, FALSE, FALSE, 5);
    
    GtkWidget *add_group_btn = gtk_button_new_with_label("➕ Add to Group");
    g_signal_connect(add_group_btn, "clicked", G_CALLBACK(on_add_to_group_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), add_group_btn, FALSE, FALSE, 5);
    
    GtkWidget *remove_group_btn = gtk_button_new_with_label("➖ Remove from Group");
    g_signal_connect(remove_group_btn, "clicked", G_CALLBACK(on_remove_from_group_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), remove_group_btn, FALSE, FALSE, 5);
    
    GtkWidget *delete_group_btn = gtk_button_new_with_label("❌ Delete Group");
    g_signal_connect(delete_group_btn, "clicked", G_CALLBACK(on_delete_group_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), delete_group_btn, FALSE, FALSE, 5);
    
    GtkWidget *view_group_btn = gtk_button_new_with_label("👁️ View Group");
    g_signal_connect(view_group_btn, "clicked", G_CALLBACK(on_view_group_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), view_group_btn, FALSE, FALSE, 5);
    
    // Separator
    GtkWidget *sep3 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_pack_start(GTK_BOX(sidebar), sep3, FALSE, FALSE, 10);
    
    // View Section
    GtkWidget *grid_btn = gtk_button_new_with_label("📊 Toggle Grid");
    g_signal_connect(grid_btn, "clicked", G_CALLBACK(on_toggle_grid), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), grid_btn, FALSE, FALSE, 5);
    
    GtkWidget *graph_btn = gtk_button_new_with_label("📈 Toggle Graphs");
    g_signal_connect(graph_btn, "clicked", G_CALLBACK(on_toggle_stats_graph), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), graph_btn, FALSE, FALSE, 5);
    
    GtkWidget *camera_btn = gtk_button_new_with_label("🎥 Camera Follow");
    g_signal_connect(camera_btn, "clicked", G_CALLBACK(on_toggle_camera_follow), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), camera_btn, FALSE, FALSE, 5);
    
    GtkWidget *speed_btn = gtk_button_new_with_label("⚡ Speed Control");
    g_signal_connect(speed_btn, "clicked", G_CALLBACK(on_adjust_speed), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), speed_btn, FALSE, FALSE, 5);
    
    // Separator
    GtkWidget *sep4 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_pack_start(GTK_BOX(sidebar), sep4, FALSE, FALSE, 10);
    
    // Save/Load Section
    GtkWidget *save_btn = gtk_button_new_with_label("💾 Save Session");
    g_signal_connect(save_btn, "clicked", G_CALLBACK(on_save_html_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), save_btn, FALSE, FALSE, 5);
    
    GtkWidget *load_btn = gtk_button_new_with_label("📂 Load Session");
    g_signal_connect(load_btn, "clicked", G_CALLBACK(on_load_html_clicked), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), load_btn, FALSE, FALSE, 5);
    
    GtkWidget *help_btn = gtk_button_new_with_label("❓ Help");
    g_signal_connect(help_btn, "clicked", G_CALLBACK(on_toggle_help), NULL);
    gtk_box_pack_start(GTK_BOX(sidebar), help_btn, FALSE, FALSE, 5);
    
    // Spacer
    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_vexpand(spacer, TRUE);
    gtk_box_pack_start(GTK_BOX(sidebar), spacer, TRUE, TRUE, 0);
    
    return sidebar;
}

// ============================================================================
// INITIALIZATION
// ============================================================================

void init_aquarium(int width, int height) {
    g_aquarium = malloc(sizeof(Aquarium));
    memset(g_aquarium, 0, sizeof(Aquarium));
    
    g_aquarium->width = width;
    g_aquarium->height = height;
    g_aquarium->is_running = 1;
    g_aquarium->next_fish_id = 1;
    g_aquarium->next_group_id = 1;
    g_aquarium->next_plant_id = 1;
    g_aquarium->next_decoration_id = 1;
    g_aquarium->total_fish_created = 0;
    g_aquarium->total_fish_dead = 0;
    g_aquarium->total_eats = 0;
    g_aquarium->total_births = 0;
    g_aquarium->simulation_speed = 1.0;
    g_aquarium->show_help = 1;
    g_aquarium->show_grid = 0;
    g_aquarium->show_stats_graph = 1;
    g_aquarium->camera_follow = 0;
    g_aquarium->paused = 0;
    g_aquarium->selected_fish = NULL;
    g_aquarium->sidebar_visible = 1;
    g_aquarium->fish_list = NULL;
    g_aquarium->group_list = NULL;
    g_aquarium->env.food_list = NULL;
    g_aquarium->env.plant_list = NULL;
    g_aquarium->env.decoration_list = NULL;
    g_aquarium->env.particle_count = 0;
    g_aquarium->env.weather.current_weather = WEATHER_SUNNY;
    g_aquarium->env.weather.intensity = 0.2;
    g_aquarium->env.stats.water_quality = 85.0;
    g_aquarium->env.stats.temperature = 24.0;
    g_aquarium->env.stats.light_level = 100.0;
    g_aquarium->env.wave_offset = 0;
    
    srand(time(NULL));
    g_aquarium->animation_timer = g_timeout_add(FRAME_INTERVAL, animation_tick, NULL);
    
    // Add initial decorations
    for (int i = 0; i < 3; i++) {
        float x = rand() % width;
        float y = height - 40 - (rand() % 60);
        spawn_decoration(x, y, "rock");
    }
    
    // Add initial plants
    for (int i = 0; i < 5; i++) {
        float x = rand() % width;
        float y = height - 50 - (rand() % 100);
        spawn_plant(x, y, "Seaweed");
    }
    
    // Add some initial fish
    for (int i = 0; i < 5; i++) {
        float x = 100 + rand() % (width - 200);
        float y = 100 + rand() % (height - 200);
        Fish *fish = create_fish("Tropical Fish", NULL, x, y, 35, 2.5,
                                 TYPE_PREY, DIET_OMNIVORE,
                                 (rand() % 2) ? GENDER_MALE : GENDER_FEMALE,
                                 (rand() % 2) ? DIRECTION_RIGHT : DIRECTION_LEFT);
        add_fish(fish);
    }
}

void cleanup_aquarium(void) {
    if (!g_aquarium) return;
    
    if (g_aquarium->animation_timer) g_source_remove(g_aquarium->animation_timer);
    
    Fish *fish = g_aquarium->fish_list;
    while (fish) {
        Fish *next = fish->next;
        g_free(fish->species);
        if (fish->image_path) g_free(fish->image_path);
        if (fish->image_left) g_object_unref(fish->image_left);
        if (fish->image_right) g_object_unref(fish->image_right);
        g_free(fish);
        fish = next;
    }
    
    Group *group = g_aquarium->group_list;
    while (group) {
        Group *next = group->next;
        g_free(group->name);
        free(group);
        group = next;
    }
    
    Plant *plant = g_aquarium->env.plant_list;
    while (plant) {
        Plant *next = plant->next;
        g_free(plant->species);
        free(plant);
        plant = next;
    }
    
    Decoration *dec = g_aquarium->env.decoration_list;
    while (dec) {
        Decoration *next = dec->next;
        g_free(dec->type);
        free(dec);
        dec = next;
    }
    
    Food *food = g_aquarium->env.food_list;
    while (food) {
        Food *next = food->next;
        free(food);
        food = next;
    }
    
    free(g_aquarium);
    g_aquarium = NULL;
}

void create_aquarium_window(void) {
    ProgramStart();
    
    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(window), DEFAULT_WIDTH, DEFAULT_HEIGHT);
    gtk_window_set_title(GTK_WINDOW(window), "🐠 Aquarium Ecosystem Simulator");
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);
    
    // Handle window resize
    g_signal_connect(window, "configure-event", G_CALLBACK(on_window_configure), NULL);
    
    // Main horizontal box
    GtkWidget *main_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_container_add(GTK_CONTAINER(window), main_hbox);
    
    // Sidebar revealer
    g_aquarium->sidebar_revealer = gtk_revealer_new();
    gtk_revealer_set_transition_type(GTK_REVEALER(g_aquarium->sidebar_revealer), 
                                      GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT);
    gtk_revealer_set_transition_duration(GTK_REVEALER(g_aquarium->sidebar_revealer), 250);
    
    GtkWidget *sidebar = create_sidebar_panel();
    gtk_container_add(GTK_CONTAINER(g_aquarium->sidebar_revealer), sidebar);
    gtk_box_pack_start(GTK_BOX(main_hbox), g_aquarium->sidebar_revealer, FALSE, FALSE, 0);
    
    // Content area
    GtkWidget *content_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_hexpand(content_vbox, TRUE);
    gtk_widget_set_vexpand(content_vbox, TRUE);
    gtk_box_pack_start(GTK_BOX(main_hbox), content_vbox, TRUE, TRUE, 0);
    
    // Top bar
    GtkWidget *top_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_margin_start(top_bar, 10);
    gtk_widget_set_margin_end(top_bar, 10);
    gtk_widget_set_margin_top(top_bar, 5);
    gtk_widget_set_margin_bottom(top_bar, 5);
    
    GtkWidget *toggle_btn = gtk_button_new_with_label("◀ Hide Menu");
    g_signal_connect(toggle_btn, "clicked", G_CALLBACK(toggle_sidebar), toggle_btn);
    gtk_box_pack_start(GTK_BOX(top_bar), toggle_btn, FALSE, FALSE, 0);
    
    g_aquarium->info_label = gtk_label_new("🐠 Aquarium Simulator");
    gtk_widget_set_hexpand(g_aquarium->info_label, TRUE);
    gtk_label_set_xalign(GTK_LABEL(g_aquarium->info_label), 0.5);
    gtk_box_pack_start(GTK_BOX(top_bar), g_aquarium->info_label, TRUE, TRUE, 0);
    
    gtk_box_pack_start(GTK_BOX(content_vbox), top_bar, FALSE, FALSE, 0);
    
    // Drawing area
    g_aquarium->drawing_area = gtk_drawing_area_new();
    gtk_widget_set_hexpand(g_aquarium->drawing_area, TRUE);
    gtk_widget_set_vexpand(g_aquarium->drawing_area, TRUE);
    
    g_signal_connect(g_aquarium->drawing_area, "draw", G_CALLBACK(draw_callback), NULL);
    g_signal_connect(g_aquarium->drawing_area, "button-press-event", G_CALLBACK(on_mouse_click), NULL);
    gtk_widget_add_events(g_aquarium->drawing_area, GDK_BUTTON_PRESS_MASK);
    gtk_box_pack_start(GTK_BOX(content_vbox), g_aquarium->drawing_area, TRUE, TRUE, 0);
    
    // Status bar
    g_aquarium->status_bar = gtk_label_new("💡 Click on fish to select | SPACE to pause | H for help");
    gtk_widget_set_margin_start(g_aquarium->status_bar, 10);
    gtk_widget_set_margin_end(g_aquarium->status_bar, 10);
    gtk_widget_set_margin_bottom(g_aquarium->status_bar, 5);
    gtk_label_set_xalign(GTK_LABEL(g_aquarium->status_bar), 0);
    gtk_box_pack_start(GTK_BOX(content_vbox), g_aquarium->status_bar, FALSE, FALSE, 0);
    
    g_signal_connect(window, "key-press-event", G_CALLBACK(on_key_press), NULL);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    
    gtk_widget_show_all(window);
    
    g_aquarium->sidebar_visible = 1;
    gtk_revealer_set_reveal_child(GTK_REVEALER(g_aquarium->sidebar_revealer), TRUE);
    
    init_aquarium(DEFAULT_WIDTH, DEFAULT_HEIGHT);
    
    MainStart();
    cleanup_aquarium();
}