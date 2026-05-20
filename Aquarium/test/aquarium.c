/* aquarium.c - Enhanced implementation with animations */
#include "aquarium.h"

Aquarium* init_aquarium() {
    Aquarium *aq = malloc(sizeof(Aquarium));
    memset(aq, 0, sizeof(Aquarium));
    
    aq->next_fish_id = 1;
    aq->next_group_id = 1;
    aq->fish_count = 0;
    aq->groups = NULL;
    aq->hovered_fish = NULL;
    aq->selected_fish = NULL;
    aq->image_count = 0;
    aq->water_ripple = 0;
    aq->light_intensity = 1.0;
    aq->frame_count = 0;
    aq->show_particles = TRUE;
    
    srand(time(NULL));
    
    // Initialize animations
    init_animations(aq);
    
    // Load default images
    load_available_images(aq);
    
    return aq;
}

void init_animations(Aquarium *aq) {
    // Initialize bubbles
    for (int i = 0; i < 50; i++) {
        aq->bubbles[i].x = rand() % AQUARIUM_WIDTH;
        aq->bubbles[i].y = rand() % AQUARIUM_HEIGHT;
        aq->bubbles[i].speed = 0.5 + (rand() % 100) / 50.0;
        aq->bubbles[i].size = 2 + (rand() % 8);
        aq->bubbles[i].alpha = 0.3 + (rand() % 70) / 100.0;
    }
    
    // Initialize seaweeds
    for (int i = 0; i < 15; i++) {
        aq->seaweeds[i].x = 20 + (rand() % (AQUARIUM_WIDTH - 40));
        aq->seaweeds[i].y = AQUARIUM_HEIGHT - 60 + (rand() % 40);
        aq->seaweeds[i].angle = 0;
        aq->seaweeds[i].speed = 0.02 + (rand() % 50) / 1000.0;
        aq->seaweeds[i].length = 40 + (rand() % 60);
    }
}

void load_available_images(Aquarium *aq) {
    // Add some default colored fish as fallbacks
    const char *default_fish[][6] = {
        {"Colorful Fish", "", "0", "2", "0"},
        {"Red Fish", "", "0", "1", "0"},
        {"Blue Tang", "", "0", "3", "0"},
        {"Yellow Fish", "", "0", "2", "0"},
        {"Green Fish", "", "0", "3", "0"},
        {"Small Fish", "", "0", "1", "0"},
        {"Large Fish", "", "0", "4", "0"},
        {"Barracuda", "", "1", "4", "3"},
        {"Shark", "", "2", "5", "4"},
        {"Piranha", "", "1", "2", "2"}
    };
    
    int num_default = sizeof(default_fish) / sizeof(default_fish[0]);
    
    for (int i = 0; i < num_default && aq->image_count < MAX_IMAGES; i++) {
        CustomFishImage *img = malloc(sizeof(CustomFishImage));
        memset(img, 0, sizeof(CustomFishImage));
        img->name = strdup(default_fish[i][0]);
        img->path = strdup(default_fish[i][1]);
        img->type = atoi(default_fish[i][2]);
        img->size = atoi(default_fish[i][3]);
        img->predator_level = atoi(default_fish[i][4]);
        
        // Create colored placeholder
        int width = img->size * 30;
        int height = img->size * 20;
        
        img->pixbuf_right = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, width, height);
        guint32 color;
        switch(i % 5) {
            case 0: color = 0xFF6666FF; break;
            case 1: color = 0x66FF66FF; break;
            case 2: color = 0x6666FFFF; break;
            case 3: color = 0xFFFF66FF; break;
            default: color = 0xFF66FFFF;
        }
        gdk_pixbuf_fill(img->pixbuf_right, color);
        
        // Draw simple fish shape
        // (Will be drawn later in the draw function)
        
        img->pixbuf_left = gdk_pixbuf_flip(img->pixbuf_right, TRUE);
        img->pixbuf_right_animated = gdk_pixbuf_copy(img->pixbuf_right);
        img->pixbuf_left_animated = gdk_pixbuf_copy(img->pixbuf_left);
        
        aq->available_images[aq->image_count++] = img;
    }
}

void add_custom_fish_image(Aquarium *aq, const char *path, const char *name,
                           int type, int size, int predator_level) {
    if (aq->image_count >= MAX_IMAGES) return;
    
    CustomFishImage *img = malloc(sizeof(CustomFishImage));
    memset(img, 0, sizeof(CustomFishImage));
    img->name = strdup(name);
    img->path = strdup(path);
    img->type = type;
    img->size = size;
    img->predator_level = predator_level;
    
    // Load and scale image
    GdkPixbuf *original = gdk_pixbuf_new_from_file(path, NULL);
    if (original) {
        int width = size * 30;
        int height = size * 20;
        img->pixbuf_right = gdk_pixbuf_scale_simple(original, width, height, GDK_INTERP_BILINEAR);
        img->pixbuf_left = gdk_pixbuf_flip(img->pixbuf_right, TRUE);
        img->pixbuf_right_animated = gdk_pixbuf_copy(img->pixbuf_right);
        img->pixbuf_left_animated = gdk_pixbuf_copy(img->pixbuf_left);
        g_object_unref(original);
    } else {
        // Create placeholder
        int width = size * 30;
        int height = size * 20;
        img->pixbuf_right = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, width, height);
        gdk_pixbuf_fill(img->pixbuf_right, 0x888888FF);
        img->pixbuf_left = gdk_pixbuf_flip(img->pixbuf_right, TRUE);
        img->pixbuf_right_animated = gdk_pixbuf_copy(img->pixbuf_right);
        img->pixbuf_left_animated = gdk_pixbuf_copy(img->pixbuf_left);
    }
    
    aq->available_images[aq->image_count++] = img;
}

void add_fish_with_image(Aquarium *aq, CustomFishImage *img, const char *name,
                         int size, int predator_level, int group_id) {
    if (aq->fish_count >= MAX_FISH) return;
    
    Fish *new_fish = malloc(sizeof(Fish));
    memset(new_fish, 0, sizeof(Fish));
    
    new_fish->id = aq->next_fish_id++;
    new_fish->image_path = img ? strdup(img->path) : NULL;
    new_fish->name = name ? strdup(name) : strdup("Fish");
    new_fish->type = img ? img->type : FISH_TYPE_NORMAL;
    new_fish->predator_level = predator_level;
    new_fish->size = size;
    new_fish->x = rand() % (AQUARIUM_WIDTH - 150) + 75;
    new_fish->y = rand() % (AQUARIUM_HEIGHT - 120) + 60;
    new_fish->direction = rand() % 2;
    new_fish->speed = 1.5 + (4 - size) * 0.5;
    if (new_fish->type != FISH_TYPE_NORMAL) new_fish->speed += 1;
    new_fish->health = 100;
    new_fish->attack_power = predator_level * 20;
    new_fish->hunger = rand() % 100;
    new_fish->wing_angle = 0;
    new_fish->bob_offset = rand() % 360;
    
    new_fish->target_x = rand() % (AQUARIUM_WIDTH - 150) + 75;
    new_fish->target_y = rand() % (AQUARIUM_HEIGHT - 120) + 60;
    
    // Find or create group
    Group *group = NULL;
    Group *curr = aq->groups;
    while (curr) {
        if (curr->id == group_id) {
            group = curr;
            break;
        }
        curr = curr->next;
    }
    
    if (!group && group_id > 0) {
        group = malloc(sizeof(Group));
        memset(group, 0, sizeof(Group));
        group->id = aq->next_group_id++;
        snprintf(group->name, sizeof(group->name), "%s Group", new_fish->name);
        group->leader_id = new_fish->id;
        group->members = new_fish;
        group->member_count = 1;
        group->group_type = new_fish->type;
        group->color[0] = rand() % 256;
        group->color[1] = rand() % 256;
        group->color[2] = rand() % 256;
        group->next = aq->groups;
        aq->groups = group;
    } else if (group) {
        Fish *last = group->members;
        while (last->next) last = last->next;
        last->next = new_fish;
        new_fish->prev = last;
        group->member_count++;
    } else {
        group = malloc(sizeof(Group));
        memset(group, 0, sizeof(Group));
        group->id = aq->next_group_id++;
        snprintf(group->name, sizeof(group->name), "%s Group", new_fish->name);
        group->leader_id = new_fish->id;
        group->members = new_fish;
        group->member_count = 1;
        group->group_type = new_fish->type;
        group->color[0] = rand() % 256;
        group->color[1] = rand() % 256;
        group->color[2] = rand() % 256;
        group->next = aq->groups;
        aq->groups = group;
    }
    
    aq->all_fish[aq->fish_count++] = new_fish;
    
    // Add particle effect for new fish
    add_particle_effect(aq, new_fish->x, new_fish->y);
    
    refresh_group_combo(aq);
    update_statistics(aq);
}

void add_particle_effect(Aquarium *aq, float x, float y) {
    for (int i = 0; i < 20; i++) {
        for (int j = 0; j < 100; j++) {
            if (aq->particles[j].life <= 0) {
                aq->particles[j].x = x + (rand() % 40) - 20;
                aq->particles[j].y = y + (rand() % 40) - 20;
                aq->particles[j].life = 30;
                break;
            }
        }
    }
}

void update_particles(Aquarium *aq) {
    for (int i = 0; i < 100; i++) {
        if (aq->particles[i].life > 0) {
            aq->particles[i].life--;
            aq->particles[i].x += (rand() % 6) - 3;
            aq->particles[i].y += (rand() % 6) - 3;
        }
    }
}

void remove_fish(Aquarium *aq, Fish *fish) {
    if (!fish) return;
    
    // Add death effect
    add_particle_effect(aq, fish->x, fish->y);
    
    // Remove from groups
    Group *group = aq->groups;
    while (group) {
        if (group->members == fish) {
            group->members = fish->next;
            if (group->members) group->members->prev = NULL;
            group->member_count--;
            if (group->leader_id == fish->id) update_leader(group);
            break;
        }
        
        Fish *curr = group->members;
        while (curr && curr->next != fish) curr = curr->next;
        if (curr && curr->next == fish) {
            curr->next = fish->next;
            if (fish->next) fish->next->prev = curr;
            group->member_count--;
            if (group->leader_id == fish->id) update_leader(group);
            break;
        }
        group = group->next;
    }
    
    // Remove empty groups
    Group *prev = NULL;
    group = aq->groups;
    while (group) {
        if (group->member_count == 0) {
            if (prev) prev->next = group->next;
            else aq->groups = group->next;
            free(group);
            break;
        }
        prev = group;
        group = group->next;
    }
    
    // Remove from array
    for (int i = 0; i < aq->fish_count; i++) {
        if (aq->all_fish[i] == fish) {
            for (int j = i; j < aq->fish_count - 1; j++) {
                aq->all_fish[j] = aq->all_fish[j + 1];
            }
            aq->fish_count--;
            break;
        }
    }
    
    if (fish->flee_timeout_id) g_source_remove(fish->flee_timeout_id);
    if (fish->attack_timeout_id) g_source_remove(fish->attack_timeout_id);
    if (fish->image_path) free(fish->image_path);
    if (fish->name) free(fish->name);
    free(fish);
}

void remove_last_fish(Aquarium *aq) {
    if (aq->fish_count > 0) {
        remove_fish(aq, aq->all_fish[aq->fish_count - 1]);
    }
}

void merge_groups(Aquarium *aq, int group1_id, int group2_id) {
    Group *group1 = NULL, *group2 = NULL, *curr = aq->groups;
    
    while (curr) {
        if (curr->id == group1_id) group1 = curr;
        if (curr->id == group2_id) group2 = curr;
        curr = curr->next;
    }
    
    if (!group1 || !group2 || group1->group_type != group2->group_type) return;
    
    Fish *last = group1->members;
    while (last->next) last = last->next;
    
    last->next = group2->members;
    group2->members->prev = last;
    group1->member_count += group2->member_count;
    
    curr = aq->groups;
    Group *prev_group = NULL;
    while (curr) {
        if (curr == group2) {
            if (prev_group) prev_group->next = curr->next;
            else aq->groups = curr->next;
            free(curr);
            break;
        }
        prev_group = curr;
        curr = curr->next;
    }
    
    refresh_group_combo(aq);
    update_statistics(aq);
}

void split_group(Aquarium *aq, int group_id) {
    Group *group = aq->groups;
    while (group) {
        if (group->id == group_id && group->member_count > 2) {
            Group *new_group = malloc(sizeof(Group));
            memset(new_group, 0, sizeof(Group));
            new_group->id = aq->next_group_id++;
            snprintf(new_group->name, sizeof(new_group->name), "Split %s", group->name);
            new_group->group_type = group->group_type;
            new_group->color[0] = rand() % 256;
            new_group->color[1] = rand() % 256;
            new_group->color[2] = rand() % 256;
            
            int split_point = group->member_count / 2;
            Fish *curr = group->members;
            for (int i = 0; i < split_point - 1 && curr; i++) curr = curr->next;
            
            if (curr) {
                new_group->members = curr->next;
                if (new_group->members) new_group->members->prev = NULL;
                curr->next = NULL;
                new_group->member_count = group->member_count - split_point;
                group->member_count = split_point;
                new_group->leader_id = new_group->members->id;
                new_group->next = aq->groups;
                aq->groups = new_group;
            } else {
                free(new_group);
            }
            break;
        }
        group = group->next;
    }
    
    refresh_group_combo(aq);
    update_statistics(aq);
}

void update_leader(Group *group) {
    if (group && group->members) {
        group->leader_id = group->members->id;
    }
}

void check_predator_attack(Aquarium *aq, Fish *predator) {
    if (predator->is_attacking || predator->hunger < 30) return;
    
    predator->hunger = (predator->hunger + 1) % 100;
    
    for (int i = 0; i < aq->fish_count; i++) {
        Fish *prey = aq->all_fish[i];
        if (prey == predator || prey->type == predator->type) continue;
        
        int can_eat = 0;
        if (predator->type == FISH_TYPE_SHARK) {
            can_eat = 1;
        } else if (predator->type == FISH_TYPE_PREDATOR) {
            can_eat = (prey->size <= predator->predator_level + 1);
        }
        
        if (can_eat) {
            float dx = predator->x - prey->x;
            float dy = predator->y - prey->y;
            float distance = sqrt(dx*dx + dy*dy);
            
            if (distance < 60) {
                predator->is_attacking = TRUE;
                predator->target_prey = prey;
                predator->target_x = prey->x;
                predator->target_y = prey->y;
                predator->hunger = 0;
                
                prey->health -= predator->attack_power;
                
                if (prey->health <= 0) {
                    add_particle_effect(aq, prey->x, prey->y);
                    remove_fish(aq, prey);
                    i--;
                }
                
                predator->attack_timeout_id = g_timeout_add(1500, attack_timeout_callback, predator);
                break;
            }
        }
    }
}

gboolean attack_timeout_callback(gpointer data) {
    Fish *fish = (Fish*)data;
    fish->is_attacking = FALSE;
    fish->target_prey = NULL;
    fish->attack_timeout_id = 0;
    return FALSE;
}

void move_fish(Fish *fish, Aquarium *aq) {
    if (!fish) return;
    
    float dx, dy;
    
    if (fish->is_fleeing) {
        fish->target_x = rand() % (AQUARIUM_WIDTH - 150) + 75;
        fish->target_y = rand() % (AQUARIUM_HEIGHT - 120) + 60;
        fish->speed = 6.0;
    } else if (fish->is_attacking && fish->target_prey) {
        fish->target_x = fish->target_prey->x;
        fish->target_y = fish->target_prey->y;
        fish->speed = 5.0;
    } else {
        fish->speed = 1.5 + (4 - fish->size) * 0.5;
        if (fish->type != FISH_TYPE_NORMAL) fish->speed += 0.8;
    }
    
    dx = fish->target_x - fish->x;
    dy = fish->target_y - fish->y;
    float distance = sqrt(dx*dx + dy*dy);
    
    if (distance < 15) {
        fish->target_x = rand() % (AQUARIUM_WIDTH - 150) + 75;
        fish->target_y = rand() % (AQUARIUM_HEIGHT - 120) + 60;
        dx = fish->target_x - fish->x;
        dy = fish->target_y - fish->y;
        distance = sqrt(dx*dx + dy*dy);
    }
    
    if (distance > 0) {
        float move_x = (dx / distance) * fish->speed;
        float move_y = (dy / distance) * fish->speed;
        
        fish->x += move_x;
        fish->y += move_y;
        
        if (move_x > 0) fish->direction = DIR_RIGHT;
        else if (move_x < 0) fish->direction = DIR_LEFT;
    }
    
    // Update animation
    fish->wing_angle += 0.1;
    fish->bob_offset += 0.05;
    
    // Keep in bounds
    if (fish->x < 30) fish->x = 30;
    if (fish->x > AQUARIUM_WIDTH - 130) fish->x = AQUARIUM_WIDTH - 130;
    if (fish->y < 40) fish->y = 40;
    if (fish->y > AQUARIUM_HEIGHT - 80) fish->y = AQUARIUM_HEIGHT - 80;
}

gboolean movement_timer_callback(gpointer data) {
    Aquarium *aq = (Aquarium*)data;
    
    for (int i = 0; i < aq->fish_count; i++) {
        move_fish(aq->all_fish[i], aq);
        
        if (aq->all_fish[i]->type != FISH_TYPE_NORMAL) {
            check_predator_attack(aq, aq->all_fish[i]);
        }
    }
    
    // Group cohesion
    Group *group = aq->groups;
    while (group) {
        Fish *leader = NULL;
        Fish *curr = group->members;
        
        while (curr) {
            if (curr->id == group->leader_id) {
                leader = curr;
                break;
            }
            curr = curr->next;
        }
        
        if (leader && !leader->is_fleeing && !leader->is_attacking) {
            curr = group->members;
            while (curr) {
                if (curr != leader && !curr->is_fleeing && !curr->is_attacking) {
                    float dx = leader->x - curr->x;
                    float dy = leader->y - curr->y;
                    if (fabs(dx) > 120 || fabs(dy) > 120) {
                        curr->target_x = leader->x + (rand() % 100 - 50);
                        curr->target_y = leader->y + (rand() % 100 - 50);
                    }
                }
                curr = curr->next;
            }
        }
        group = group->next;
    }
    
    update_particles(aq);
    gtk_widget_queue_draw(aq->drawing_area);
    return TRUE;
}

gboolean animation_timer_callback(gpointer data) {
    Aquarium *aq = (Aquarium*)data;
    
    // Update water ripple
    aq->water_ripple += 0.05;
    
    // Update light intensity (simulate day/night cycle)
    aq->light_intensity = 0.5 + sin(aq->frame_count * 0.01) * 0.3;
    
    // Update bubbles
    for (int i = 0; i < 50; i++) {
        aq->bubbles[i].y -= aq->bubbles[i].speed;
        if (aq->bubbles[i].y < 0) {
            aq->bubbles[i].y = AQUARIUM_HEIGHT;
            aq->bubbles[i].x = rand() % AQUARIUM_WIDTH;
        }
    }
    
    // Update seaweeds
    for (int i = 0; i < 15; i++) {
        aq->seaweeds[i].angle += aq->seaweeds[i].speed;
    }
    
    aq->frame_count++;
    gtk_widget_queue_draw(aq->drawing_area);
    return TRUE;
}

void draw_animated_background(Aquarium *aq, cairo_t *cr) {
    int width = AQUARIUM_WIDTH;
    int height = AQUARIUM_HEIGHT;
    
    // Water gradient with ripple effect
    cairo_pattern_t *pattern = cairo_pattern_create_linear(0, 0, 0, height);
    
    float r1 = 0.05 + sin(aq->water_ripple) * 0.02;
    float g1 = 0.2 + cos(aq->water_ripple * 0.7) * 0.05;
    float b1 = 0.4 + sin(aq->water_ripple * 0.5) * 0.05;
    
    float r2 = 0.02 + cos(aq->water_ripple * 0.8) * 0.01;
    float g2 = 0.1 + sin(aq->water_ripple) * 0.03;
    float b2 = 0.25 + cos(aq->water_ripple * 0.6) * 0.05;
    
    cairo_pattern_add_color_stop_rgb(pattern, 0, r1, g1, b1);
    cairo_pattern_add_color_stop_rgb(pattern, 0.5, r2, g2, b2);
    cairo_pattern_add_color_stop_rgb(pattern, 1, 0.02, 0.08, 0.15);
    
    cairo_set_source(cr, pattern);
    cairo_paint(cr);
    cairo_pattern_destroy(pattern);
    
    // Light rays
    if (aq->light_intensity > 0.5) {
        cairo_save(cr);
        for (int i = 0; i < 5; i++) {
            float ray_x = 100 + i * 200 + sin(aq->water_ripple * 2) * 20;
            cairo_move_to(cr, ray_x, 0);
            cairo_line_to(cr, ray_x - 80, height);
            cairo_line_to(cr, ray_x + 80, height);
            cairo_close_path(cr);
            cairo_set_source_rgba(cr, 1, 1, 0.8, 0.05);
            cairo_fill(cr);
        }
        cairo_restore(cr);
    }
    
    // Draw sand bottom with texture
    cairo_rectangle(cr, 0, height - 80, width, 80);
    cairo_set_source_rgb(cr, 0.76, 0.70, 0.55);
    cairo_fill(cr);
    
    // Sand ripples
    for (int i = 0; i < 20; i++) {
        float ripple_y = height - 70 + sin(aq->water_ripple * 2 + i) * 5;
        cairo_move_to(cr, i * 65, ripple_y);
        cairo_line_to(cr, (i + 1) * 65, height - 70 + sin(aq->water_ripple * 2 + i + 1) * 5);
        cairo_set_source_rgba(cr, 0.6, 0.5, 0.4, 0.5);
        cairo_set_line_width(cr, 2);
        cairo_stroke(cr);
    }
    
    // Draw seaweeds
    for (int i = 0; i < 15; i++) {
        Seaweed *s = &aq->seaweeds[i];
        cairo_move_to(cr, s->x, s->y);
        
        for (int j = 0; j < s->length; j += 10) {
            float x_offset = sin(s->angle + j * 0.1) * 8;
            cairo_line_to(cr, s->x + x_offset, s->y - j);
        }
        
        cairo_set_source_rgb(cr, 0.2, 0.5, 0.2);
        cairo_set_line_width(cr, 6);
        cairo_stroke(cr);
    }
    
    // Draw bubbles
    for (int i = 0; i < 50; i++) {
        Bubble *b = &aq->bubbles[i];
        cairo_arc(cr, b->x, b->y, b->size, 0, 2 * M_PI);
        cairo_set_source_rgba(cr, 1, 1, 1, b->alpha);
        cairo_fill(cr);
        
        // Bubble highlight
        cairo_arc(cr, b->x - b->size * 0.3, b->y - b->size * 0.3, b->size * 0.3, 0, 2 * M_PI);
        cairo_set_source_rgba(cr, 1, 1, 1, b->alpha * 0.8);
        cairo_fill(cr);
    }
    
    // Draw particles
    for (int i = 0; i < 100; i++) {
        if (aq->particles[i].life > 0) {
            cairo_arc(cr, aq->particles[i].x, aq->particles[i].y, 2, 0, 2 * M_PI);
            cairo_set_source_rgba(cr, 1, 1, 0, aq->particles[i].life / 30.0);
            cairo_fill(cr);
        }
    }
}

void draw_aquarium(GtkWidget *widget, cairo_t *cr, gpointer data) {
    Aquarium *aq = (Aquarium*)data;
    
    // Draw animated background
    draw_animated_background(aq, cr);
    
    // Draw all fish
    for (int i = 0; i < aq->fish_count; i++) {
        Fish *fish = aq->all_fish[i];
        
        // Find fish image
        CustomFishImage *fish_img = NULL;
        for (int j = 0; j < aq->image_count; j++) {
            if (aq->available_images[j]->name && fish->name && 
                strcmp(aq->available_images[j]->name, fish->name) == 0) {
                fish_img = aq->available_images[j];
                break;
            }
        }
        
        if (fish_img && fish_img->pixbuf_right) {
            cairo_save(cr);
            
            // Apply fish bobbing animation
            float bob = sin(fish->bob_offset) * 3;
            float wing = sin(fish->wing_angle) * 5;
            
            cairo_translate(cr, fish->x, fish->y + bob);
            
            // Get the appropriate image
            GdkPixbuf *img = (fish->direction == DIR_RIGHT) ? 
                             fish_img->pixbuf_right : fish_img->pixbuf_left;
            
            // Apply wing animation effect
            if (fish->wing_angle > 0) {
                cairo_scale(cr, 1, 1 + wing * 0.02);
            }
            
            gdk_cairo_set_source_pixbuf(cr, img, 0, 0);
            cairo_paint(cr);
            cairo_restore(cr);
        } else {
            // Fallback drawing with animation
            cairo_save(cr);
            float bob = sin(fish->bob_offset) * 3;
            cairo_translate(cr, fish->x, fish->y + bob);
            
            // Draw fish body
            cairo_rectangle(cr, 0, 0, fish->size * 30, fish->size * 20);
            
            if (fish->type != FISH_TYPE_NORMAL) {
                cairo_set_source_rgb(cr, 1, 0.2, 0.2);
            } else {
                Group *g = aq->groups;
                while (g) {
                    Fish *f = g->members;
                    while (f) {
                        if (f->id == fish->id) {
                            cairo_set_source_rgb(cr, g->color[0]/255.0, 
                                                g->color[1]/255.0, g->color[2]/255.0);
                            break;
                        }
                        f = f->next;
                    }
                    if (g->members) break;
                    g = g->next;
                }
            }
            cairo_fill(cr);
            
            // Draw eye
            cairo_arc(cr, fish->size * 25, fish->size * 10, fish->size * 2, 0, 2 * M_PI);
            cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_fill(cr);
            cairo_arc(cr, fish->size * 26, fish->size * 9, fish->size, 0, 2 * M_PI);
            cairo_set_source_rgb(cr, 0, 0, 0);
            cairo_fill(cr);
            
            cairo_restore(cr);
        }
        
        // Draw leader crown
        Group *group = aq->groups;
        while (group) {
            if (group->leader_id == fish->id) {
                cairo_save(cr);
                cairo_translate(cr, fish->x + fish->size * 12, fish->y - 15);
                cairo_set_source_rgb(cr, 1, 0.84, 0);
                cairo_rectangle(cr, 0, 0, 25, 15);
                cairo_fill(cr);
                cairo_set_source_rgb(cr, 1, 0.5, 0);
                cairo_move_to(cr, 12, -5);
                cairo_line_to(cr, 5, 0);
                cairo_line_to(cr, 19, 0);
                cairo_fill(cr);
                cairo_restore(cr);
                break;
            }
            group = group->next;
        }
        
        // Draw attack effect
        if (fish->is_attacking) {
            cairo_save(cr);
            cairo_translate(cr, fish->x + fish->size * 15, fish->y + fish->size * 10);
            for (int r = 0; r < 3; r++) {
                cairo_arc(cr, 0, 0, fish->size * 8 + r * 5, 0, 2 * M_PI);
                cairo_set_source_rgba(cr, 1, 0, 0, 0.3 - r * 0.1);
                cairo_fill(cr);
            }
            cairo_restore(cr);
        }
        
        // Draw flee effect
        if (fish->is_fleeing) {
            cairo_save(cr);
            cairo_translate(cr, fish->x + fish->size * 15, fish->y + fish->size * 10);
            for (int r = 0; r < 3; r++) {
                cairo_arc(cr, 0, 0, fish->size * 10 + r * 5, 0, 2 * M_PI);
                cairo_set_source_rgba(cr, 1, 1, 0, 0.3 - r * 0.1);
                cairo_fill(cr);
            }
            cairo_restore(cr);
        }
        
        // Draw health bar
        if (fish->health < 100) {
            int bar_width = fish->size * 25;
            int bar_height = 5;
            cairo_rectangle(cr, fish->x + 5, fish->y - 10, bar_width, bar_height);
            cairo_set_source_rgb(cr, 0.5, 0, 0);
            cairo_fill(cr);
            cairo_rectangle(cr, fish->x + 5, fish->y - 10, bar_width * fish->health / 100, bar_height);
            cairo_set_source_rgb(cr, 0, 1, 0);
            cairo_fill(cr);
        }
        
        // Draw name tag
        if (aq->selected_fish == fish) {
            cairo_set_source_rgba(cr, 0, 0, 0, 0.7);
            cairo_rectangle(cr, fish->x - 5, fish->y - 25, strlen(fish->name) * 6 + 10, 18);
            cairo_fill(cr);
            cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 10);
            cairo_move_to(cr, fish->x, fish->y - 15);
            cairo_show_text(cr, fish->name);
        }
    }
    
    // Draw water surface reflection
    cairo_set_source_rgba(cr, 1, 1, 1, 0.1);
    for (int i = 0; i < 10; i++) {
        float x = i * 100 + sin(aq->water_ripple * 3) * 30;
        cairo_rectangle(cr, x, 0, 50, 15);
        cairo_fill(cr);
    }
}

gboolean flee_timeout_callback(gpointer data) {
    Fish *fish = (Fish*)data;
    fish->is_fleeing = FALSE;
    fish->flee_timeout_id = 0;
    return FALSE;
}

void check_hover(Aquarium *aq, int mouse_x, int mouse_y) {
    Fish *hovered = NULL;
    
    for (int i = 0; i < aq->fish_count; i++) {
        Fish *fish = aq->all_fish[i];
        int fish_width = fish->size * 30;
        int fish_height = fish->size * 20;
        
        if (mouse_x >= fish->x && mouse_x <= fish->x + fish_width &&
            mouse_y >= fish->y && mouse_y <= fish->y + fish_height) {
            hovered = fish;
            break;
        }
    }
    
    if (hovered && hovered != aq->hovered_fish && !hovered->is_fleeing) {
        if (hovered->flee_timeout_id) g_source_remove(hovered->flee_timeout_id);
        hovered->is_fleeing = TRUE;
        hovered->flee_timeout_id = g_timeout_add(FLEE_DURATION, flee_timeout_callback, hovered);
        add_particle_effect(aq, hovered->x, hovered->y);
    }
    
    aq->hovered_fish = hovered;
}

gboolean on_mouse_move(GtkWidget *widget, GdkEventMotion *event, gpointer data) {
    Aquarium *aq = (Aquarium*)data;
    check_hover(aq, (int)event->x, (int)event->y);
    return TRUE;
}

gboolean on_mouse_click(GtkWidget *widget, GdkEventButton *event, gpointer data) {
    Aquarium *aq = (Aquarium*)data;
    if (event->button == 1) {
        for (int i = 0; i < aq->fish_count; i++) {
            Fish *fish = aq->all_fish[i];
            int fish_width = fish->size * 30;
            int fish_height = fish->size * 20;
            
            if (event->x >= fish->x && event->x <= fish->x + fish_width &&
                event->y >= fish->y && event->y <= fish->y + fish_height) {
                aq->selected_fish = fish;
                char *type_str;
                switch(fish->type) {
                    case FISH_TYPE_NORMAL: type_str = "Normal Fish"; break;
                    case FISH_TYPE_PREDATOR: type_str = "Predator"; break;
                    case FISH_TYPE_SHARK: type_str = "SHARK!"; break;
                    default: type_str = "Unknown";
                }
                char info[256];
                snprintf(info, sizeof(info), 
                         "Selected: %s | Type: %s | Size: %d | Health: %d | Hunger: %d%%",
                         fish->name, type_str, fish->size, fish->health, fish->hunger);
                gtk_label_set_text(GTK_LABEL(aq->stats_label), info);
                break;
            }
        }
    }
    return TRUE;
}

void update_statistics(Aquarium *aq) {
    int normal_count = 0, predator_count = 0, shark_count = 0;
    int group_count = 0;
    
    for (int i = 0; i < aq->fish_count; i++) {
        switch(aq->all_fish[i]->type) {
            case FISH_TYPE_NORMAL: normal_count++; break;
            case FISH_TYPE_PREDATOR: predator_count++; break;
            case FISH_TYPE_SHARK: shark_count++; break;
            default: normal_count++;
        }
    }
    
    Group *g = aq->groups;
    while (g) {
        group_count++;
        g = g->next;
    }
    
    char stats[256];
    snprintf(stats, sizeof(stats), 
             "🐟 Total: %d | 🐠 Normal: %d | 🦈 Predators: %d | 👥 Groups: %d | 🌊 Level: %d",
             aq->fish_count, normal_count, predator_count + shark_count, group_count, 
             (int)(aq->light_intensity * 10));
    gtk_label_set_text(GTK_LABEL(aq->stats_label), stats);
}

void refresh_group_combo(Aquarium *aq) {
    if (!aq->group_combo) return;
    
    GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(aq->group_combo)));
    gtk_list_store_clear(store);
    
    GtkTreeIter iter;
    gtk_list_store_append(store, &iter);
    gtk_list_store_set(store, &iter, 0, "New Group", 1, 0, -1);
    
    Group *group = aq->groups;
    while (group) {
        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter, 0, group->name, 1, group->id, -1);
        group = group->next;
    }
}

void cleanup_aquarium(Aquarium *aq) {
    if (aq->movement_timer) g_source_remove(aq->movement_timer);
    if (aq->animation_timer) g_source_remove(aq->animation_timer);
    
    for (int i = 0; i < aq->fish_count; i++) {
        if (aq->all_fish[i]) {
            if (aq->all_fish[i]->image_path) free(aq->all_fish[i]->image_path);
            if (aq->all_fish[i]->name) free(aq->all_fish[i]->name);
            free(aq->all_fish[i]);
        }
    }
    
    Group *curr = aq->groups;
    while (curr) {
        Group *next = curr->next;
        free(curr);
        curr = next;
    }
    
    for (int i = 0; i < aq->image_count; i++) {
        if (aq->available_images[i]->pixbuf_right) 
            g_object_unref(aq->available_images[i]->pixbuf_right);
        if (aq->available_images[i]->pixbuf_left) 
            g_object_unref(aq->available_images[i]->pixbuf_left);
        if (aq->available_images[i]->pixbuf_right_animated)
            g_object_unref(aq->available_images[i]->pixbuf_right_animated);
        if (aq->available_images[i]->pixbuf_left_animated)
            g_object_unref(aq->available_images[i]->pixbuf_left_animated);
        free(aq->available_images[i]->name);
        free(aq->available_images[i]->path);
        free(aq->available_images[i]);
    }
    
    free(aq);
}