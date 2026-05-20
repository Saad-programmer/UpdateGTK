// Aquarium.c - Fixed version (replace cairo_ellipse with cairo_arc)
#include "structures.h"
#include <math.h>
#include <time.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#define MAX_FISH 500
#define MAX_GROUPS 30
#define TIMEOUT_MS 16
#define AVOID_DISTANCE 120
#define EAT_DISTANCE 25
#define FOLLOW_DISTANCE 80
#define MAX_PARTICLES 800
#define MAX_BUBBLES 150
#define MAX_PREDATION_RULES 100

typedef struct {
    double x, y;
    double vx, vy;
    int life;
    int max_life;
    int type;
    double size;
    guint8 r, g, b;
} Particle;

typedef struct {
    int predator_group_id;
    int prey_group_id;
} PredationRule;

typedef struct {
    double x, y;
    double vx, vy;
    int group_id;
    int is_leader;
    int is_fleeing;
    int fleeing_from_id;
    int following_big_fish_id;
    int width, height;
    double angle;
    double body_angle;
    double tail_phase;
    double fin_angle;
    int age;
    double scale;
    char name[50];
    double hunger;
    double energy;
    int is_dead;
    int death_animation;
} Fish;

typedef struct {
    int group_id;
    char *image_path;
    char *group_name;
    double base_speed;
    double agility;
    double strength;
    int member_count;
    int members_indices[MAX_FISH];
    GdkPixbuf *pixbuf_cache;
    cairo_surface_t *surface;
    cairo_surface_t *surface_flipped;
    int img_width, img_height;
    int leader_index;
    int is_predator;
    double color_r, color_g, color_b;
    int fish_width;
    int fish_height;
    int can_be_eaten_by[MAX_GROUPS];
    int can_eat_groups[MAX_GROUPS];
    int predation_rules_count;
    int hierarchy_level;
} FishGroup;

// Global variables
Fish fishes[MAX_FISH];
FishGroup groups[MAX_GROUPS];
Particle particles[MAX_PARTICLES];
PredationRule predation_rules[MAX_PREDATION_RULES];
int predation_rules_count = 0;
int fish_count = 0;
int group_count = 0;
GtkWidget *drawing_area;
window *main_window;
box *sidebar;
box *main_hbox;
box *groups_list_box;
box *predation_rules_box;
int animation_timeout_id = 0;
double hover_x = 0, hover_y = 0;
int is_fullscreen = 1;
cairo_surface_t *background_surface = NULL;
int current_width = 1920;
int current_height = 1080;
double time_of_day = 0.5;
int selected_fish_index = -1;
double mouse_press_x = 0, mouse_press_y = 0;
int dragging = 0;
double camera_x = 0, camera_y = 0;
double zoom = 1.0;
GtkWidget *stats_label;
GtkWidget *predation_rules_textview;
int creating_rule_step = 0;
int temp_predator_id = -1;

// Function prototypes
void add_fish(int group_id);
void create_fish_group(const char *image_path, const char *group_name, double speed, int is_predator, int width, int height);
void update_animation();
gboolean on_draw(GtkWidget *widget, cairo_t *cr, gpointer data);
gboolean on_mouse_move(GtkWidget *widget, GdkEventMotion *event, gpointer data);
gboolean on_mouse_button(GtkWidget *widget, GdkEventButton *event, gpointer data);
gboolean on_mouse_release(GtkWidget *widget, GdkEventButton *event, gpointer data);
gboolean animation_tick(gpointer data);
gboolean flee_timeout(gpointer data);
void eat_fish(int predator_idx, int prey_idx);
void delete_fish(int fish_idx);
void load_background();
void toggle_fullscreen();
void draw_bubbles(cairo_t *cr, int width, int height);
void refresh_groups_list();
void refresh_predation_rules_list();
void on_add_normal_fish(GtkWidget *widget, gpointer data);
void on_add_fish_group(GtkWidget *widget, gpointer data);
void on_add_predator_group(GtkWidget *widget, gpointer data);
void on_delete_fish(GtkWidget *widget, gpointer data);
void on_window_configure(GtkWidget *widget, GdkEventConfigure *event, gpointer data);
void add_particle(double x, double y, int type);
void update_particles();
void draw_particles(cairo_t *cr);
void draw_underwater_plants(cairo_t *cr, int width, int height);
void draw_caustics(cairo_t *cr, int width, int height);
void update_stats();
void on_feed_fish(GtkWidget *widget, gpointer data);
void on_clean_aquarium(GtkWidget *widget, gpointer data);
void on_time_changed(GtkRange *range, gpointer data);
gboolean on_scroll(GtkWidget *widget, GdkEventScroll *event, gpointer data);
void on_add_predation_rule(GtkWidget *widget, gpointer data);
void on_remove_predation_rule(GtkWidget *widget, gpointer data);
int can_eat(int predator_group_id, int prey_group_id);
int get_hierarchy_level(int group_id);
void update_leaders();
void follow_big_fish_logic();

void add_particle(double x, double y, int type) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].life) {
            particles[i].x = x;
            particles[i].y = y;
            particles[i].vx = ((rand() % 100) - 50) / 20.0;
            particles[i].vy = ((rand() % 100) - 50) / 20.0;
            particles[i].life = 30 + rand() % 30;
            particles[i].max_life = particles[i].life;
            particles[i].type = type;
            particles[i].size = 2 + (rand() % 6);
            
            if (type == 0) {
                particles[i].r = 100 + rand() % 155;
                particles[i].g = 150 + rand() % 105;
                particles[i].b = 255;
                particles[i].vy = -2 - (rand() % 5);
            } else if (type == 1) {
                particles[i].r = 255;
                particles[i].g = 200 + rand() % 55;
                particles[i].b = 100;
            } else {
                particles[i].r = 200;
                particles[i].g = 200;
                particles[i].b = 255;
                particles[i].size = 5;
            }
            break;
        }
    }
}

void update_particles() {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (particles[i].life > 0) {
            particles[i].x += particles[i].vx;
            particles[i].y += particles[i].vy;
            particles[i].life--;
            
            if (particles[i].type == 0) {
                particles[i].vy -= 0.1;
            }
            
            if (particles[i].x < -100) particles[i].x = current_width + 100;
            if (particles[i].x > current_width + 100) particles[i].x = -100;
            if (particles[i].y < -100) particles[i].life = 0;
            if (particles[i].y > current_height + 100) particles[i].life = 0;
        }
    }
}

void draw_particles(cairo_t *cr) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (particles[i].life > 0) {
            double alpha = (double)particles[i].life / particles[i].max_life;
            cairo_set_source_rgba(cr, particles[i].r/255.0, particles[i].g/255.0, particles[i].b/255.0, alpha * 0.7);
            
            if (particles[i].type == 2) {
                cairo_set_line_width(cr, 1);
                cairo_arc(cr, particles[i].x, particles[i].y, particles[i].size * (1 - alpha), 0, 2 * M_PI);
                cairo_stroke(cr);
            } else {
                cairo_arc(cr, particles[i].x, particles[i].y, particles[i].size * alpha, 0, 2 * M_PI);
                cairo_fill(cr);
            }
        }
    }
}

void draw_underwater_plants(cairo_t *cr, int width, int height) {
    cairo_save(cr);
    
    for (int i = 0; i < 80; i++) {
        double x = (i * 97) % width;
        double base_y = height - 30;
        double plant_height = 80 + (i % 150);
        
        cairo_pattern_t *grad = cairo_pattern_create_linear(x, base_y, x, base_y - plant_height);
        cairo_pattern_add_color_stop_rgb(grad, 0, 0.1, 0.35, 0.1);
        cairo_pattern_add_color_stop_rgb(grad, 1, 0.15, 0.55, 0.15);
        
        cairo_move_to(cr, x, base_y);
        
        for (double y = 0; y <= plant_height; y += 8) {
            double offset = sin(y * 0.04 + time_of_day * 8) * 12;
            cairo_line_to(cr, x + offset, base_y - y);
        }
        
        cairo_line_to(cr, x, base_y);
        cairo_set_source(cr, grad);
        cairo_fill(cr);
        cairo_pattern_destroy(grad);
        
        cairo_move_to(cr, x, base_y - plant_height/2);
        cairo_line_to(cr, x + 20, base_y - plant_height/2 - 25);
        cairo_line_to(cr, x - 5, base_y - plant_height/2 - 15);
        cairo_set_source_rgba(cr, 0.15, 0.45, 0.15, 0.9);
        cairo_fill(cr);
    }
    
    cairo_restore(cr);
}

void draw_caustics(cairo_t *cr, int width, int height) {
    static int caustic_frame = 0;
    caustic_frame++;
    
    cairo_save(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 0.7, 0.08);
    
    for (int i = 0; i < 50; i++) {
        double x = (i * 131 + caustic_frame * 2) % width;
        double y = height - 80 + sin(caustic_frame * 0.015 + i) * 15;
        
        cairo_move_to(cr, x, y);
        cairo_line_to(cr, x + 40, y - 25);
        cairo_line_to(cr, x - 40, y - 25);
        cairo_fill(cr);
    }
    
    cairo_restore(cr);
}

void load_background() {
    if (background_surface) {
        cairo_surface_destroy(background_surface);
    }
    
    background_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, current_width, current_height);
    cairo_t *cr = cairo_create(background_surface);
    
    cairo_pattern_t *gradient = cairo_pattern_create_linear(0, 0, 0, current_height);
    
    double r, g, b;
    if (time_of_day < 0.5) {
        r = 0.02 + time_of_day * 0.08;
        g = 0.04 + time_of_day * 0.18;
        b = 0.18 + time_of_day * 0.28;
    } else {
        r = 0.08 + (time_of_day - 0.5) * 0.25;
        g = 0.15 + (time_of_day - 0.5) * 0.18;
        b = 0.38 - (time_of_day - 0.5) * 0.15;
    }
    
    cairo_pattern_add_color_stop_rgb(gradient, 0.0, r, g, b);
    cairo_pattern_add_color_stop_rgb(gradient, 0.3, r*0.85, g*0.92, b*0.92);
    cairo_pattern_add_color_stop_rgb(gradient, 0.6, r*0.7, g*0.8, b*0.85);
    cairo_pattern_add_color_stop_rgb(gradient, 1.0, r*0.5, g*0.6, b*0.75);
    
    cairo_rectangle(cr, 0, 0, current_width, current_height);
    cairo_set_source(cr, gradient);
    cairo_fill(cr);
    cairo_pattern_destroy(gradient);
    
    double sun_y = current_height * 0.15;
    double sun_radius = 60;
    if (time_of_day > 0.25 && time_of_day < 0.75) {
        cairo_set_source_rgba(cr, 1.0, 0.85, 0.4, 0.25);
        cairo_arc(cr, current_width * 0.85, sun_y, sun_radius, 0, 2 * M_PI);
        cairo_fill(cr);
        
        for (int i = 0; i < 16; i++) {
            double angle = i * M_PI * 2 / 16;
            cairo_move_to(cr, current_width * 0.85, sun_y);
            cairo_line_to(cr, current_width * 0.85 + cos(angle) * (sun_radius + 30), 
                              sun_y + sin(angle) * (sun_radius + 30));
            cairo_set_line_width(cr, 2);
            cairo_stroke(cr);
        }
    }
    
    cairo_set_source_rgba(cr, 1.0, 1.0, 0.9, 0.04);
    for (int i = 0; i < 40; i++) {
        double x = (rand() % current_width);
        cairo_move_to(cr, x, 0);
        cairo_line_to(cr, x + (rand() % 500) - 250, current_height);
        cairo_line_to(cr, x + (rand() % 300) - 150, current_height);
        cairo_fill(cr);
    }
    
    cairo_destroy(cr);
}

void draw_bubbles(cairo_t *cr, int width, int height) {
    static int bubble_frame = 0;
    bubble_frame = (bubble_frame + 1) % 360;
    
    for (int i = 0; i < MAX_BUBBLES; i++) {
        int x = (i * 179 + bubble_frame * 2) % width;
        int y = (height - (i * 43 + bubble_frame * 4) % height);
        int size = 3 + (i % 18);
        
        cairo_set_source_rgba(cr, 0.6, 0.75, 1.0, 0.3);
        cairo_arc(cr, x, y, size, 0, 2 * M_PI);
        cairo_fill(cr);
        
        cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.6);
        cairo_arc(cr, x - size/3, y - size/3, size/4, 0, 2 * M_PI);
        cairo_fill(cr);
    }
}

void create_fish_group(const char *image_path, const char *group_name, double speed, int is_predator, int fish_width, int fish_height) {
    if (group_count >= MAX_GROUPS) return;
    
    groups[group_count].group_id = group_count;
    groups[group_count].image_path = g_strdup(image_path);
    groups[group_count].group_name = g_strdup(group_name);
    groups[group_count].base_speed = speed;
    groups[group_count].agility = 0.8 + (rand() % 70) / 100.0;
    groups[group_count].strength = 0.3 + (rand() % 100) / 100.0;
    groups[group_count].member_count = 0;
    groups[group_count].leader_index = -1;
    groups[group_count].is_predator = is_predator;
    groups[group_count].fish_width = fish_width;
    groups[group_count].fish_height = fish_height;
    groups[group_count].hierarchy_level = group_count;
    groups[group_count].predation_rules_count = 0;
    
    for (int i = 0; i < MAX_GROUPS; i++) {
        groups[group_count].can_be_eaten_by[i] = 0;
        groups[group_count].can_eat_groups[i] = 0;
    }
    
    groups[group_count].color_r = 0.25 + (rand() % 75) / 100.0;
    groups[group_count].color_g = 0.2 + (rand() % 70) / 100.0;
    groups[group_count].color_b = 0.35 + (rand() % 65) / 100.0;
    
    groups[group_count].surface = NULL;
    groups[group_count].surface_flipped = NULL;
    
    group_count++;
    refresh_groups_list();
    refresh_predation_rules_list();
    update_stats();
    
    for (int i = 0; i < 30; i++) {
        add_particle(current_width/2, current_height/2, 1);
    }
}

void add_fish(int group_id) {
    if (fish_count >= MAX_FISH) return;
    if (group_id >= group_count) return;
    
    Fish *f = &fishes[fish_count];
    f->group_id = group_id;
    f->is_leader = 0;
    f->is_fleeing = 0;
    f->fleeing_from_id = -1;
    f->following_big_fish_id = -1;
    f->age = 0;
    f->scale = 0.7 + (rand() % 60) / 100.0;
    f->hunger = 0.3 + (rand() % 50) / 100.0;
    f->energy = 0.7 + (rand() % 30) / 100.0;
    f->is_dead = 0;
    f->death_animation = 0;
    f->tail_phase = (rand() % 360) * M_PI / 180;
    f->body_angle = 0;
    f->fin_angle = 0;
    
    sprintf(f->name, "%s #%d", groups[group_id].group_name, fish_count + 1);
    
    f->x = (rand() % (current_width - 300)) + 150;
    f->y = (rand() % (current_height - 300)) + 150;
    
    double angle = (rand() % 360) * M_PI / 180.0;
    f->vx = cos(angle) * groups[group_id].base_speed;
    f->vy = sin(angle) * groups[group_id].base_speed;
    
    groups[group_id].members_indices[groups[group_id].member_count] = fish_count;
    
    fish_count++;
    groups[group_id].member_count++;
    
    update_leaders();
    update_stats();
    
    add_particle(f->x, f->y, 2);
}

void update_leaders() {
    for (int gid = 0; gid < group_count; gid++) {
        if (groups[gid].member_count > 0) {
            int new_leader = -1;
            for (int i = 0; i < groups[gid].member_count; i++) {
                int fish_idx = groups[gid].members_indices[i];
                if (fish_idx >= 0 && fish_idx < fish_count && !fishes[fish_idx].is_dead) {
                    if (new_leader == -1 || fishes[fish_idx].age > fishes[new_leader].age) {
                        new_leader = fish_idx;
                    }
                }
            }
            
            if (new_leader != -1) {
                if (groups[gid].leader_index != -1 && groups[gid].leader_index < fish_count) {
                    fishes[groups[gid].leader_index].is_leader = 0;
                }
                fishes[new_leader].is_leader = 1;
                groups[gid].leader_index = new_leader;
            }
        } else {
            groups[gid].leader_index = -1;
        }
    }
}

int can_eat(int predator_group_id, int prey_group_id) {
    FishGroup *predator = &groups[predator_group_id];
    return predator->can_eat_groups[prey_group_id];
}

int get_hierarchy_level(int group_id) {
    return groups[group_id].hierarchy_level;
}

void follow_big_fish_logic() {
    for (int i = 0; i < fish_count; i++) {
        Fish *small = &fishes[i];
        if (small->is_dead || small->is_fleeing) continue;
        
        FishGroup *small_group = &groups[small->group_id];
        int is_small_predator = small_group->is_predator;
        
        small->following_big_fish_id = -1;
        
        if (!is_small_predator) {
            int best_big_fish = -1;
            double best_distance = FOLLOW_DISTANCE * 2;
            
            for (int j = 0; j < fish_count; j++) {
                if (i == j) continue;
                Fish *big = &fishes[j];
                if (big->is_dead) continue;
                
                FishGroup *big_group = &groups[big->group_id];
                
                if (!big_group->is_predator && !can_eat(big->group_id, small->group_id)) {
                    double dx = big->x - small->x;
                    double dy = big->y - small->y;
                    double dist = sqrt(dx*dx + dy*dy);
                    
                    if (dist < best_distance && dist < FOLLOW_DISTANCE) {
                        best_distance = dist;
                        best_big_fish = j;
                    }
                }
            }
            
            if (best_big_fish != -1) {
                small->following_big_fish_id = best_big_fish;
            }
        }
    }
}

void eat_fish(int predator_idx, int prey_idx) {
    if (predator_idx == prey_idx) return;
    if (fishes[predator_idx].is_dead || fishes[prey_idx].is_dead) return;
    
    Fish *predator = &fishes[predator_idx];
    Fish *prey = &fishes[prey_idx];
    
    if (can_eat(predator->group_id, prey->group_id)) {
        for (int i = 0; i < 20; i++) {
            add_particle(prey->x, prey->y, 1);
        }
        
        predator->hunger = 0.1;
        predator->energy = 1.0;
        
        delete_fish(prey_idx);
    }
}

void delete_fish(int fish_idx) {
    if (fish_idx < 0 || fish_idx >= fish_count) return;
    
    Fish *f = &fishes[fish_idx];
    if (f->is_dead) return;
    
    f->is_dead = 1;
    
    for (int i = 0; i < 30; i++) {
        add_particle(f->x, f->y, 1);
    }
    
    FishGroup *g = &groups[f->group_id];
    
    int group_pos = -1;
    for (int i = 0; i < g->member_count; i++) {
        if (g->members_indices[i] == fish_idx) {
            group_pos = i;
            break;
        }
    }
    
    if (group_pos >= 0) {
        for (int i = group_pos; i < g->member_count - 1; i++) {
            g->members_indices[i] = g->members_indices[i + 1];
        }
        g->member_count--;
    }
    
    for (int i = fish_idx; i < fish_count - 1; i++) {
        fishes[i] = fishes[i + 1];
    }
    fish_count--;
    
    for (int gid = 0; gid < group_count; gid++) {
        for (int i = 0; i < groups[gid].member_count; i++) {
            if (groups[gid].members_indices[i] > fish_idx) {
                groups[gid].members_indices[i]--;
            }
        }
        if (groups[gid].leader_index == fish_idx) {
            groups[gid].leader_index = -1;
        } else if (groups[gid].leader_index > fish_idx) {
            groups[gid].leader_index--;
        }
    }
    
    update_leaders();
    update_stats();
}

void update_fish_movement() {
    for (int i = 0; i < fish_count; i++) {
        Fish *f = &fishes[i];
        if (f->is_dead) continue;
        
        FishGroup *g = &groups[f->group_id];
        
        f->age++;
        f->tail_phase += 0.15;
        f->body_angle = sin(f->tail_phase * 0.8) * 0.15;
        f->fin_angle = sin(f->tail_phase * 1.2) * 0.4;
        
        f->hunger += 0.0005;
        f->energy -= 0.0003;
        
        int is_being_chased = 0;
        int chaser_id = -1;
        
        for (int j = 0; j < fish_count; j++) {
            if (i == j) continue;
            Fish *other = &fishes[j];
            if (other->is_dead) continue;
            
            FishGroup *other_group = &groups[other->group_id];
            
            double dx = other->x - f->x;
            double dy = other->y - f->y;
            double dist = sqrt(dx*dx + dy*dy);
            
            if (can_eat(other->group_id, f->group_id)) {
                if (dist < AVOID_DISTANCE) {
                    is_being_chased = 1;
                    chaser_id = j;
                    double angle = atan2(dy, dx);
                    double flee_speed = g->base_speed * 2.5;
                    f->vx = -cos(angle) * flee_speed;
                    f->vy = -sin(angle) * flee_speed;
                    f->is_fleeing = 1;
                    f->fleeing_from_id = j;
                    
                    if (dist < EAT_DISTANCE) {
                        eat_fish(j, i);
                        break;
                    }
                }
            }
        }
        
        if (!is_being_chased && f->is_fleeing) {
            f->is_fleeing = 0;
            f->fleeing_from_id = -1;
        }
        
        if (!is_being_chased && f->following_big_fish_id >= 0 && f->following_big_fish_id < fish_count) {
            Fish *big = &fishes[f->following_big_fish_id];
            if (!big->is_dead) {
                double dx = big->x - f->x;
                double dy = big->y - f->y;
                double dist = sqrt(dx*dx + dy*dy);
                
                if (dist > 40) {
                    double angle = atan2(dy, dx);
                    double target_vx = cos(angle) * g->base_speed * 0.7;
                    double target_vy = sin(angle) * g->base_speed * 0.7;
                    f->vx = f->vx * 0.95 + target_vx * 0.05;
                    f->vy = f->vy * 0.95 + target_vy * 0.05;
                } else {
                    double orbit_angle = atan2(dy, dx) + 1.5;
                    f->vx = cos(orbit_angle) * g->base_speed * 0.5;
                    f->vy = sin(orbit_angle) * g->base_speed * 0.5;
                }
            } else {
                f->following_big_fish_id = -1;
            }
        }
        
        if (!is_being_chased && !f->is_fleeing && f->following_big_fish_id == -1) {
            if (f->is_leader) {
                if (rand() % 100 < 1) {
                    double angle = (rand() % 360) * M_PI / 180.0;
                    f->vx = cos(angle) * g->base_speed;
                    f->vy = sin(angle) * g->base_speed;
                }
                f->vx += ((rand() % 100) - 50) / 800.0;
                f->vy += ((rand() % 100) - 50) / 800.0;
            } else if (g->leader_index >= 0 && g->leader_index < fish_count) {
                Fish *leader = &fishes[g->leader_index];
                if (!leader->is_dead) {
                    double dx = leader->x - f->x;
                    double dy = leader->y - f->y;
                    double dist = sqrt(dx*dx + dy*dy);
                    if (dist > 60) {
                        double angle = atan2(dy, dx);
                        double target_vx = cos(angle) * g->base_speed;
                        double target_vy = sin(angle) * g->base_speed;
                        f->vx = f->vx * 0.92 + target_vx * 0.08;
                        f->vy = f->vy * 0.92 + target_vy * 0.08;
                    } else {
                        f->vx += ((rand() % 100) - 50) / 500.0;
                        f->vy += ((rand() % 100) - 50) / 500.0;
                    }
                }
            } else {
                f->vx += ((rand() % 100) - 50) / 600.0;
                f->vy += ((rand() % 100) - 50) / 600.0;
            }
        }
        
        f->x += f->vx;
        f->y += f->vy;
        
        int padding = 100;
        if (f->x < -padding) f->x = current_width + padding;
        if (f->x > current_width + padding) f->x = -padding;
        if (f->y < -padding) f->y = current_height + padding;
        if (f->y > current_height + padding) f->y = -padding;
        
        double len = sqrt(f->vx*f->vx + f->vy*f->vy);
        double max_speed = f->is_fleeing ? g->base_speed * 2.5 : g->base_speed * 1.3;
        if (len > max_speed && max_speed > 0) {
            f->vx = (f->vx / len) * max_speed;
            f->vy = (f->vy / len) * max_speed;
        }
        
        f->angle = atan2(f->vy, f->vx);
    }
    
    follow_big_fish_logic();
}

gboolean on_draw(GtkWidget *widget, cairo_t *cr, gpointer data) {
    GtkAllocation allocation;
    gtk_widget_get_allocation(widget, &allocation);
    
    if (allocation.width != current_width || allocation.height != current_height) {
        current_width = allocation.width;
        current_height = allocation.height;
        load_background();
    }
    
    cairo_save(cr);
    cairo_translate(cr, camera_x, camera_y);
    cairo_scale(cr, zoom, zoom);
    
    if (background_surface) {
        cairo_set_source_surface(cr, background_surface, 0, 0);
        cairo_paint(cr);
    }
    
    draw_underwater_plants(cr, current_width, current_height);
    draw_caustics(cr, current_width, current_height);
    draw_bubbles(cr, current_width, current_height);
    
    for (int i = 0; i < fish_count; i++) {
        Fish *f = &fishes[i];
        if (f->is_dead) continue;
        
        FishGroup *g = &groups[f->group_id];
        
        cairo_save(cr);
        cairo_translate(cr, f->x, f->y);
        cairo_rotate(cr, f->angle);
        
        double body_width = g->fish_width * f->scale;
        double body_height = g->fish_height * f->scale;
        double tail_swing = sin(f->tail_phase) * 0.6;
        
        cairo_pattern_t *body_grad = cairo_pattern_create_linear(-body_width/2, 0, body_width/2, 0);
        cairo_pattern_add_color_stop_rgb(body_grad, 0, g->color_r * 0.6, g->color_g * 0.5, g->color_b * 0.7);
        cairo_pattern_add_color_stop_rgb(body_grad, 0.5, g->color_r, g->color_g, g->color_b);
        cairo_pattern_add_color_stop_rgb(body_grad, 1, g->color_r * 0.7, g->color_g * 0.6, g->color_b * 0.8);
        
        cairo_save(cr);
        cairo_translate(cr, 0, 0);
        cairo_rotate(cr, f->body_angle);
        cairo_scale(cr, 1, 0.8);
        cairo_arc(cr, 0, 0, body_width/2, 0, 2 * M_PI);
        cairo_restore(cr);
        cairo_set_source(cr, body_grad);
        cairo_fill(cr);
        cairo_pattern_destroy(body_grad);
        
        cairo_set_source_rgb(cr, g->color_r * 0.5, g->color_g * 0.4, g->color_b * 0.6);
        cairo_save(cr);
        cairo_translate(cr, body_width * 0.3, -body_height * 0.2);
        cairo_rotate(cr, f->fin_angle);
        cairo_move_to(cr, 0, 0);
        cairo_line_to(cr, -body_width * 0.2, -body_height * 0.3);
        cairo_line_to(cr, -body_width * 0.35, -body_height * 0.15);
        cairo_fill(cr);
        cairo_restore(cr);
        
        cairo_save(cr);
        cairo_translate(cr, body_width * 0.3, body_height * 0.2);
        cairo_rotate(cr, -f->fin_angle);
        cairo_move_to(cr, 0, 0);
        cairo_line_to(cr, -body_width * 0.2, body_height * 0.3);
        cairo_line_to(cr, -body_width * 0.35, body_height * 0.15);
        cairo_fill(cr);
        cairo_restore(cr);
        
        cairo_save(cr);
        cairo_translate(cr, -body_width * 0.45, 0);
        cairo_rotate(cr, tail_swing * 0.8);
        cairo_move_to(cr, 0, 0);
        cairo_line_to(cr, -body_width * 0.3, -body_height * 0.35);
        cairo_line_to(cr, -body_width * 0.5, 0);
        cairo_line_to(cr, -body_width * 0.3, body_height * 0.35);
        cairo_fill(cr);
        cairo_restore(cr);
        
        cairo_save(cr);
        cairo_translate(cr, -body_width * 0.55, 0);
        cairo_rotate(cr, -tail_swing * 0.6);
        cairo_move_to(cr, 0, 0);
        cairo_line_to(cr, -body_width * 0.25, -body_height * 0.25);
        cairo_line_to(cr, -body_width * 0.4, 0);
        cairo_line_to(cr, -body_width * 0.25, body_height * 0.25);
        cairo_fill(cr);
        cairo_restore(cr);
        
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_arc(cr, body_width * 0.25, -body_height * 0.2, body_height * 0.08, 0, 2 * M_PI);
        cairo_fill(cr);
        cairo_set_source_rgb(cr, 0, 0, 0);
        cairo_arc(cr, body_width * 0.27, -body_height * 0.22, body_height * 0.04, 0, 2 * M_PI);
        cairo_fill(cr);
        
        if (g->is_predator) {
            cairo_set_source_rgb(cr, 0.8, 0.2, 0.2);
            for (int t = 0; t < 4; t++) {
                cairo_move_to(cr, body_width * 0.4 + t*3, -body_height * 0.15);
                cairo_line_to(cr, body_width * 0.5 + t*2, -body_height * 0.25);
                cairo_line_to(cr, body_width * 0.4 + t*3, -body_height * 0.1);
                cairo_fill(cr);
            }
        }
        
        cairo_restore(cr);
        
        if (f->is_leader && !f->is_fleeing) {
            cairo_save(cr);
            cairo_set_source_rgb(cr, 1.0, 0.85, 0.2);
            cairo_arc(cr, f->x, f->y - body_height - 5, 8, 0, 2 * M_PI);
            cairo_fill(cr);
            cairo_set_source_rgb(cr, 1.0, 0.6, 0.0);
            cairo_arc(cr, f->x, f->y - body_height - 5, 4, 0, 2 * M_PI);
            cairo_fill(cr);
            cairo_restore(cr);
        }
        
        if (selected_fish_index == i) {
            cairo_save(cr);
            cairo_set_source_rgba(cr, 0, 0, 0, 0.7);
            cairo_rectangle(cr, f->x - 50, f->y - body_height - 30, 100, 22);
            cairo_fill(cr);
            cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_select_font_face(cr, "Arial", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 11);
            cairo_move_to(cr, f->x - 45, f->y - body_height - 15);
            cairo_show_text(cr, f->name);
            cairo_restore(cr);
        }
        
        if (f->is_fleeing) {
            cairo_save(cr);
            cairo_set_source_rgba(cr, 1, 0.5, 0, 0.4);
            cairo_arc(cr, f->x, f->y, body_width/2 + 10, 0, 2 * M_PI);
            cairo_fill(cr);
            cairo_restore(cr);
        }
    }
    
    draw_particles(cr);
    cairo_restore(cr);
    
    return FALSE;
}

gboolean on_mouse_move(GtkWidget *widget, GdkEventMotion *event, gpointer data) {
    hover_x = event->x / zoom - camera_x;
    hover_y = event->y / zoom - camera_y;
    
    if (dragging) {
        camera_x = event->x - mouse_press_x;
        camera_y = event->y - mouse_press_y;
        return TRUE;
    }
    
    for (int i = 0; i < fish_count; i++) {
        Fish *f = &fishes[i];
        if (f->is_dead) continue;
        
        FishGroup *g = &groups[f->group_id];
        double fish_width = g->fish_width * f->scale;
        double fish_height = g->fish_height * f->scale;
        
        double dx = f->x - hover_x;
        double dy = f->y - hover_y;
        double dist = sqrt(dx*dx + dy*dy);
        if (dist < fish_width) {
            if (selected_fish_index != i) {
                selected_fish_index = i;
                update_stats();
            }
            break;
        } else if (selected_fish_index == i) {
            selected_fish_index = -1;
            update_stats();
        }
    }
    
    return FALSE;
}

gboolean on_mouse_button(GtkWidget *widget, GdkEventButton *event, gpointer data) {
    if (event->button == 1) {
        dragging = 1;
        mouse_press_x = event->x - camera_x;
        mouse_press_y = event->y - camera_y;
    } else if (event->button == 3) {
        double x = event->x / zoom - camera_x;
        double y = event->y / zoom - camera_y;
        for (int i = 0; i < 50; i++) {
            add_particle(x + (rand() % 80) - 40, y + (rand() % 80) - 40, 1);
        }
        for (int i = 0; i < fish_count; i++) {
            double dx = fishes[i].x - x;
            double dy = fishes[i].y - y;
            double dist = sqrt(dx*dx + dy*dy);
            if (dist < 120) {
                fishes[i].hunger = 0.1;
                fishes[i].energy = 1.0;
            }
        }
    }
    return TRUE;
}

gboolean on_mouse_release(GtkWidget *widget, GdkEventButton *event, gpointer data) {
    dragging = 0;
    return TRUE;
}

gboolean on_scroll(GtkWidget *widget, GdkEventScroll *event, gpointer data) {
    if (event->direction == GDK_SCROLL_UP) {
        zoom *= 1.1;
    } else if (event->direction == GDK_SCROLL_DOWN) {
        zoom /= 1.1;
    }
    if (zoom < 0.3) zoom = 0.3;
    if (zoom > 4.0) zoom = 4.0;
    gtk_widget_queue_draw(widget);
    return TRUE;
}

gboolean animation_tick(gpointer data) {
    update_fish_movement();
    update_particles();
    time_of_day += 0.0003;
    if (time_of_day > 1.0) time_of_day = 0;
    load_background();
    
    if (drawing_area) {
        gtk_widget_queue_draw(drawing_area);
    }
    return TRUE;
}

void toggle_fullscreen() {
    is_fullscreen = !is_fullscreen;
    if (is_fullscreen) {
        gtk_window_fullscreen(GTK_WINDOW(main_window->win));
    } else {
        gtk_window_unfullscreen(GTK_WINDOW(main_window->win));
    }
}

void update_stats() {
    if (!stats_label) return;
    
    char stats[2048];
    int predator_count = 0;
    int normal_count = 0;
    
    for (int i = 0; i < fish_count; i++) {
        if (!fishes[i].is_dead) {
            if (groups[fishes[i].group_id].is_predator) predator_count++;
            else normal_count++;
        }
    }
    
    snprintf(stats, sizeof(stats),
             "<span size='large'><b>🐠 AQUARIUM STATS</b></span>\n\n"
             "<span foreground='#87CEEB'>━━━━━━━━━━━━━━━━━━━━━</span>\n\n"
             "🐟 <b>Total Fish:</b> %d\n"
             "🦈 <b>Predators:</b> %d\n"
             "🐠 <b>Normal Fish:</b> %d\n"
             "👥 <b>Fish Groups:</b> %d\n"
             "⚖️ <b>Predation Rules:</b> %d\n\n"
             "✨ <b>Selected Fish:</b> %s\n"
             "🎯 <b>Group:</b> %s\n"
             "👑 <b>Leader:</b> %s\n"
             "🍽️ <b>Hunger:</b> %.0f%%\n\n"
             "<span foreground='#FFD700'>━━━━━━━━━━━━━━━━━━━━━</span>\n"
             "💡 <b>Tips:</b>\n"
             "• Hover = Select fish\n"
             "• Right-click = Add food\n"
             "• Drag = Move camera\n"
             "• Scroll = Zoom\n"
             "• Predators eat prey based on rules",
             fish_count, predator_count, normal_count, group_count, predation_rules_count,
             (selected_fish_index >= 0 && selected_fish_index < fish_count && !fishes[selected_fish_index].is_dead) ? fishes[selected_fish_index].name : "None",
             (selected_fish_index >= 0 && selected_fish_index < fish_count && !fishes[selected_fish_index].is_dead) ? 
                 groups[fishes[selected_fish_index].group_id].group_name : "None",
             (selected_fish_index >= 0 && selected_fish_index < fish_count && !fishes[selected_fish_index].is_dead && fishes[selected_fish_index].is_leader) ? "Yes" : "No",
             (selected_fish_index >= 0 && selected_fish_index < fish_count && !fishes[selected_fish_index].is_dead) ? 
                 (fishes[selected_fish_index].hunger * 100) : 0);
    
    gtk_label_set_markup(GTK_LABEL(stats_label), stats);
}

void refresh_groups_list() {
    if (groups_list_box) {
        clear_box(groups_list_box);
    }
    
    for (int i = 0; i < group_count; i++) {
        char button_text[256];
        const char *icon = groups[i].is_predator ? "🦈" : "🐟";
        snprintf(button_text, sizeof(button_text), "%s %s (%.1f) %dx%d", 
                 icon, groups[i].group_name, groups[i].base_speed, groups[i].fish_width, groups[i].fish_height);
        
        button *group_btn = create_button();
        group_btn->label = g_strdup(button_text);
        group_btn->bg_color = groups[i].is_predator ? g_strdup("#e74c3c") : g_strdup("#2ecc71");
        group_btn->click_callback = on_add_normal_fish;
        group_btn->callback_data = GINT_TO_POINTER(i);
        update_button(group_btn);
        add_to_box(groups_list_box, group_btn->button);
    }
}

void refresh_predation_rules_list() {
    if (predation_rules_box) {
        clear_box(predation_rules_box);
    }
    
    for (int i = 0; i < group_count; i++) {
        char group_title[256];
        snprintf(group_title, sizeof(group_title), "📁 %s (ID:%d)", groups[i].group_name, i);
        label *group_label = create_label();
        group_label->text = g_strdup(group_title);
        group_label->color = g_strdup("#FFD700");
        group_label->style = g_strdup("bold");
        update_label(group_label);
        add_to_box(predation_rules_box, group_label->label);
        
        char eats_text[512] = "Eats: ";
        int has_eats = 0;
        for (int j = 0; j < group_count; j++) {
            if (groups[i].can_eat_groups[j]) {
                char temp[64];
                snprintf(temp, sizeof(temp), "%s(%d) ", groups[j].group_name, j);
                strcat(eats_text, temp);
                has_eats = 1;
            }
        }
        if (!has_eats) strcat(eats_text, "None");
        
        label *eats_label = create_label();
        eats_label->text = g_strdup(eats_text);
        eats_label->color = g_strdup("#aaa");
        eats_label->font_family = g_strdup("monospace");
        update_label(eats_label);
        add_to_box(predation_rules_box, eats_label->label);
        
        GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
        add_to_box(predation_rules_box, sep);
    }
}

void on_add_normal_fish(GtkWidget *widget, gpointer data) {
    int group_id = GPOINTER_TO_INT(data);
    if (group_id >= 0 && group_id < group_count) {
        add_fish(group_id);
        update_stats();
    }
}

void on_feed_fish(GtkWidget *widget, gpointer data) {
    for (int i = 0; i < fish_count; i++) {
        if (!fishes[i].is_dead) {
            fishes[i].hunger = 0.1;
            fishes[i].energy = 1.0;
            for (int j = 0; j < 3; j++) {
                add_particle(fishes[i].x, fishes[i].y, 1);
            }
        }
    }
    update_stats();
}

void on_clean_aquarium(GtkWidget *widget, gpointer data) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        particles[i].life = 0;
    }
    update_stats();
}

void on_time_changed(GtkRange *range, gpointer data) {
    time_of_day = gtk_range_get_value(range);
    load_background();
}

void on_add_fish_group(GtkWidget *widget, gpointer data) {
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Select Fish Image",
                                                     GTK_WINDOW(main_window->win),
                                                     GTK_FILE_CHOOSER_ACTION_OPEN,
                                                     "_Cancel", GTK_RESPONSE_CANCEL,
                                                     "_Open", GTK_RESPONSE_ACCEPT,
                                                     NULL);
    
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "Image Files");
    gtk_file_filter_add_pixbuf_formats(filter);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        
        GtkWidget *name_dialog = gtk_dialog_new_with_buttons("Fish Group Configuration",
                                                              GTK_WINDOW(main_window->win),
                                                              GTK_DIALOG_MODAL,
                                                              "_OK", GTK_RESPONSE_OK,
                                                              NULL);
        GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(name_dialog));
        
        GtkWidget *grid = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
        gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
        
        GtkWidget *name_entry = gtk_entry_new();
        gtk_entry_set_placeholder_text(GTK_ENTRY(name_entry), "Group Name");
        
        GtkWidget *speed_spin = gtk_spin_button_new_with_range(0.5, 8.0, 0.5);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(speed_spin), 2.5);
        
        GtkWidget *width_spin = gtk_spin_button_new_with_range(20, 120, 5);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(width_spin), 50);
        
        GtkWidget *height_spin = gtk_spin_button_new_with_range(20, 100, 5);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(height_spin), 40);
        
        GtkWidget *predator_check = gtk_check_button_new_with_label("Is Predator Group");
        
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Group Name:"), 0, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), name_entry, 1, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Speed:"), 0, 1, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), speed_spin, 1, 1, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Width (px):"), 0, 2, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), width_spin, 1, 2, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Height (px):"), 0, 3, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), height_spin, 1, 3, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), predator_check, 0, 4, 2, 1);
        
        gtk_container_add(GTK_CONTAINER(content), grid);
        gtk_widget_show_all(content);
        
        if (gtk_dialog_run(GTK_DIALOG(name_dialog)) == GTK_RESPONSE_OK) {
            const char *group_name = gtk_entry_get_text(GTK_ENTRY(name_entry));
            if (strlen(group_name) == 0) group_name = "Fish";
            double speed = gtk_spin_button_get_value(GTK_SPIN_BUTTON(speed_spin));
            int is_predator = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(predator_check));
            int fwidth = (int)gtk_spin_button_get_value(GTK_SPIN_BUTTON(width_spin));
            int fheight = (int)gtk_spin_button_get_value(GTK_SPIN_BUTTON(height_spin));
            
            create_fish_group(filename, group_name, speed, is_predator, fwidth, fheight);
        }
        gtk_widget_destroy(name_dialog);
        g_free(filename);
    }
    gtk_widget_destroy(dialog);
}

void on_add_predator_group(GtkWidget *widget, gpointer data) {
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Select Predator Image",
                                                     GTK_WINDOW(main_window->win),
                                                     GTK_FILE_CHOOSER_ACTION_OPEN,
                                                     "_Cancel", GTK_RESPONSE_CANCEL,
                                                     "_Open", GTK_RESPONSE_ACCEPT,
                                                     NULL);
    
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "Image Files");
    gtk_file_filter_add_pixbuf_formats(filter);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        
        GtkWidget *config_dialog = gtk_dialog_new_with_buttons("Predator Configuration",
                                                                GTK_WINDOW(main_window->win),
                                                                GTK_DIALOG_MODAL,
                                                                "_OK", GTK_RESPONSE_OK,
                                                                NULL);
        GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(config_dialog));
        
        GtkWidget *grid = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
        gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
        
        GtkWidget *name_entry = gtk_entry_new();
        gtk_entry_set_placeholder_text(GTK_ENTRY(name_entry), "Predator Name");
        
        GtkWidget *speed_spin = gtk_spin_button_new_with_range(1.0, 10.0, 0.5);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(speed_spin), 3.5);
        
        GtkWidget *width_spin = gtk_spin_button_new_with_range(30, 150, 5);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(width_spin), 65);
        
        GtkWidget *height_spin = gtk_spin_button_new_with_range(25, 120, 5);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(height_spin), 50);
        
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Predator Name:"), 0, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), name_entry, 1, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Speed:"), 0, 1, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), speed_spin, 1, 1, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Width (px):"), 0, 2, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), width_spin, 1, 2, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Height (px):"), 0, 3, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), height_spin, 1, 3, 1, 1);
        
        gtk_container_add(GTK_CONTAINER(content), grid);
        gtk_widget_show_all(content);
        
        if (gtk_dialog_run(GTK_DIALOG(config_dialog)) == GTK_RESPONSE_OK) {
            const char *group_name = gtk_entry_get_text(GTK_ENTRY(name_entry));
            if (strlen(group_name) == 0) group_name = "Predator";
            double speed = gtk_spin_button_get_value(GTK_SPIN_BUTTON(speed_spin));
            int fwidth = (int)gtk_spin_button_get_value(GTK_SPIN_BUTTON(width_spin));
            int fheight = (int)gtk_spin_button_get_value(GTK_SPIN_BUTTON(height_spin));
            
            create_fish_group(filename, group_name, speed, 1, fwidth, fheight);
        }
        gtk_widget_destroy(config_dialog);
        g_free(filename);
    }
    gtk_widget_destroy(dialog);
}

void on_add_predation_rule(GtkWidget *widget, gpointer data) {
    if (group_count < 2) {
        GtkWidget *msg = gtk_message_dialog_new(GTK_WINDOW(main_window->win),
                                                 GTK_DIALOG_MODAL,
                                                 GTK_MESSAGE_INFO,
                                                 GTK_BUTTONS_OK,
                                                 "Create at least 2 fish groups first!");
        gtk_dialog_run(GTK_DIALOG(msg));
        gtk_widget_destroy(msg);
        return;
    }
    
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Add Predation Rule",
                                                     GTK_WINDOW(main_window->win),
                                                     GTK_DIALOG_MODAL,
                                                     "_Cancel", GTK_RESPONSE_CANCEL,
                                                     "_OK", GTK_RESPONSE_OK,
                                                     NULL);
    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    
    GtkWidget *predator_combo = gtk_combo_box_text_new();
    GtkWidget *prey_combo = gtk_combo_box_text_new();
    
    for (int i = 0; i < group_count; i++) {
        char text[256];
        snprintf(text, sizeof(text), "%s (ID:%d)", groups[i].group_name, i);
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(predator_combo), text);
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(prey_combo), text);
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(predator_combo), 0);
    gtk_combo_box_set_active(GTK_COMBO_BOX(prey_combo), 1);
    
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Predator:"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), predator_combo, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new("Prey:"), 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), prey_combo, 1, 1, 1, 1);
    
    gtk_container_add(GTK_CONTAINER(content), grid);
    gtk_widget_show_all(content);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK) {
        int predator_id = gtk_combo_box_get_active(GTK_COMBO_BOX(predator_combo));
        int prey_id = gtk_combo_box_get_active(GTK_COMBO_BOX(prey_combo));
        
        if (predator_id != prey_id && predator_id >= 0 && prey_id >= 0) {
            groups[predator_id].can_eat_groups[prey_id] = 1;
            groups[prey_id].can_be_eaten_by[predator_id] = 1;
            
            predation_rules[predation_rules_count].predator_group_id = predator_id;
            predation_rules[predation_rules_count].prey_group_id = prey_id;
            predation_rules_count++;
            
            refresh_predation_rules_list();
            update_stats();
            
            char msg[256];
            snprintf(msg, sizeof(msg), "Added rule: %s eats %s", 
                     groups[predator_id].group_name, groups[prey_id].group_name);
            GtkWidget *notif = gtk_message_dialog_new(GTK_WINDOW(main_window->win),
                                                       GTK_DIALOG_MODAL,
                                                       GTK_MESSAGE_INFO,
                                                       GTK_BUTTONS_OK,
                                                       "%s", msg);
            gtk_dialog_run(GTK_DIALOG(notif));
            gtk_widget_destroy(notif);
        }
    }
    gtk_widget_destroy(dialog);
}

void on_remove_predation_rule(GtkWidget *widget, gpointer data) {
    if (predation_rules_count == 0) {
        GtkWidget *msg = gtk_message_dialog_new(GTK_WINDOW(main_window->win),
                                                 GTK_DIALOG_MODAL,
                                                 GTK_MESSAGE_INFO,
                                                 GTK_BUTTONS_OK,
                                                 "No predation rules to remove!");
        gtk_dialog_run(GTK_DIALOG(msg));
        gtk_widget_destroy(msg);
        return;
    }
    
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Remove Predation Rule",
                                                     GTK_WINDOW(main_window->win),
                                                     GTK_DIALOG_MODAL,
                                                     "_Cancel", GTK_RESPONSE_CANCEL,
                                                     "_Remove", GTK_RESPONSE_OK,
                                                     NULL);
    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    
    GtkWidget *combo = gtk_combo_box_text_new();
    for (int i = 0; i < predation_rules_count; i++) {
        char text[256];
        snprintf(text, sizeof(text), "%s eats %s", 
                 groups[predation_rules[i].predator_group_id].group_name,
                 groups[predation_rules[i].prey_group_id].group_name);
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), text);
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo), 0);
    
    gtk_container_add(GTK_CONTAINER(content), combo);
    gtk_widget_show_all(content);
    
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK) {
        int rule_idx = gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
        if (rule_idx >= 0 && rule_idx < predation_rules_count) {
            int predator_id = predation_rules[rule_idx].predator_group_id;
            int prey_id = predation_rules[rule_idx].prey_group_id;
            
            groups[predator_id].can_eat_groups[prey_id] = 0;
            groups[prey_id].can_be_eaten_by[predator_id] = 0;
            
            for (int i = rule_idx; i < predation_rules_count - 1; i++) {
                predation_rules[i] = predation_rules[i + 1];
            }
            predation_rules_count--;
            
            refresh_predation_rules_list();
            update_stats();
        }
    }
    gtk_widget_destroy(dialog);
}

void on_delete_fish(GtkWidget *widget, gpointer data) {
    if (fish_count > 0) {
        delete_fish(fish_count - 1);
    }
}

void on_window_configure(GtkWidget *widget, GdkEventConfigure *event, gpointer data) {
    current_width = event->width;
    current_height = event->height;
    load_background();
}

int main(int argc, char *argv[]) {
    srand(time(NULL));
    
    ProgramStart();
    
    main_window = create_window();
    main_window->title = "🐠 AQUARIUM SIMULATOR ULTIMATE - REALISTIC EDITION";
    main_window->width = 1920;
    main_window->height = 1080;
    main_window->resizable = TRUE;
    main_window->fullscreen = TRUE;
    update_window(main_window);
    
    g_signal_connect(main_window->win, "configure-event", G_CALLBACK(on_window_configure), NULL);
    
    main_hbox = create_hbox(0, FALSE);
    
    sidebar = create_vbox(10, FALSE);
    sidebar->width = 320;
    sidebar->bg_color = g_strdup("rgba(0, 0, 0, 0.92)");
    sidebar->margin_top = sidebar->margin_bottom = sidebar->margin_left = sidebar->margin_right = 10;
    update_box(sidebar);
    
    label *title_label = create_label();
    title_label->text = "🐠 AQUARIUM STUDIO ULTIMATE 🐙\nREALISTIC EDITION";
    title_label->color = g_strdup("#FFD700");
    title_label->style = g_strdup("bold");
    title_label->font_family = g_strdup("Arial Black");
    update_label(title_label);
    add_to_box(sidebar, title_label->label);
    
    stats_label = gtk_label_new("");
    gtk_label_set_markup(GTK_LABEL(stats_label), "<span size='large'>Loading...</span>");
    gtk_widget_set_halign(stats_label, GTK_ALIGN_START);
    gtk_label_set_line_wrap(GTK_LABEL(stats_label), TRUE);
    add_to_box(sidebar, stats_label);
    
    GtkWidget *sep1 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    add_to_box(sidebar, sep1);
    
    label *groups_title = create_label();
    groups_title->text = "📁 FISH GROUPS:";
    groups_title->color = g_strdup("#FFD700");
    groups_title->style = g_strdup("bold");
    update_label(groups_title);
    add_to_box(sidebar, groups_title->label);
    
    GtkWidget *groups_scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(groups_scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(groups_scrolled, -1, 180);
    
    groups_list_box = create_vbox(5, FALSE);
    gtk_container_add(GTK_CONTAINER(groups_scrolled), get_box_widget(groups_list_box));
    add_to_box(sidebar, groups_scrolled);
    
    button *create_fish_btn = create_button();
    create_fish_btn->label = "🐟 CREATE FISH GROUP";
    create_fish_btn->bg_color = g_strdup("#2ecc71");
    create_fish_btn->click_callback = on_add_fish_group;
    update_button(create_fish_btn);
    add_to_box(sidebar, create_fish_btn->button);
    
    button *create_predator_btn = create_button();
    create_predator_btn->label = "🦈 CREATE PREDATOR GROUP";
    create_predator_btn->bg_color = g_strdup("#e74c3c");
    create_predator_btn->click_callback = on_add_predator_group;
    update_button(create_predator_btn);
    add_to_box(sidebar, create_predator_btn->button);
    
    GtkWidget *sep2 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    add_to_box(sidebar, sep2);
    
    label *rules_title = create_label();
    rules_title->text = "⚖️ PREDATION RULES:";
    rules_title->color = g_strdup("#FFD700");
    rules_title->style = g_strdup("bold");
    update_label(rules_title);
    add_to_box(sidebar, rules_title->label);
    
    GtkWidget *rules_scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(rules_scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(rules_scrolled, -1, 150);
    
    predation_rules_box = create_vbox(5, FALSE);
    gtk_container_add(GTK_CONTAINER(rules_scrolled), get_box_widget(predation_rules_box));
    add_to_box(sidebar, rules_scrolled);
    
    button *add_rule_btn = create_button();
    add_rule_btn->label = "➕ ADD PREDATION RULE";
    add_rule_btn->bg_color = g_strdup("#3498db");
    add_rule_btn->click_callback = on_add_predation_rule;
    update_button(add_rule_btn);
    add_to_box(sidebar, add_rule_btn->button);
    
    button *remove_rule_btn = create_button();
    remove_rule_btn->label = "➖ REMOVE PREDATION RULE";
    remove_rule_btn->bg_color = g_strdup("#e67e22");
    remove_rule_btn->click_callback = on_remove_predation_rule;
    update_button(remove_rule_btn);
    add_to_box(sidebar, remove_rule_btn->button);
    
    GtkWidget *sep3 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    add_to_box(sidebar, sep3);
    
    button *feed_btn = create_button();
    feed_btn->label = "🍕 FEED ALL FISH";
    feed_btn->bg_color = g_strdup("#f39c12");
    feed_btn->click_callback = on_feed_fish;
    update_button(feed_btn);
    add_to_box(sidebar, feed_btn->button);
    
    button *clean_btn = create_button();
    clean_btn->label = "✨ CLEAN AQUARIUM";
    clean_btn->bg_color = g_strdup("#1abc9c");
    clean_btn->click_callback = on_clean_aquarium;
    update_button(clean_btn);
    add_to_box(sidebar, clean_btn->button);
    
    button *delete_btn = create_button();
    delete_btn->label = "🗑️ DELETE LAST FISH";
    delete_btn->bg_color = g_strdup("#e74c3c");
    delete_btn->click_callback = on_delete_fish;
    update_button(delete_btn);
    add_to_box(sidebar, delete_btn->button);
    
    button *fullscreen_btn = create_button();
    fullscreen_btn->label = "🖥️ TOGGLE FULLSCREEN";
    fullscreen_btn->bg_color = g_strdup("#9b59b6");
    fullscreen_btn->click_callback = toggle_fullscreen;
    update_button(fullscreen_btn);
    add_to_box(sidebar, fullscreen_btn->button);
    
    label *time_label = create_label();
    time_label->text = "🌞 TIME OF DAY:";
    time_label->color = g_strdup("#87CEEB");
    update_label(time_label);
    add_to_box(sidebar, time_label->label);
    
    GtkWidget *time_slider_widget = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 1, 0.01);
    gtk_range_set_value(GTK_RANGE(time_slider_widget), 0.5);
    g_signal_connect(time_slider_widget, "value-changed", G_CALLBACK(on_time_changed), NULL);
    add_to_box(sidebar, time_slider_widget);
    
    label *tips_label = create_label();
    tips_label->text = "💡 <b>PRO TIPS:</b>\n"
                       "• Click group buttons to add fish\n"
                       "• Click fish to select & view stats\n"
                       "• Right-click anywhere to add food\n"
                       "• Drag background to move camera\n"
                       "• Scroll to zoom in/out\n"
                       "• Predators eat prey based on rules\n"
                       "• Small fish follow bigger safe fish\n"
                       "• Leaders are oldest fish in group\n"
                       "• Feed fish to keep them healthy!";
    tips_label->color = g_strdup("#aaa");
    tips_label->style = g_strdup("italic");
    update_label(tips_label);
    add_to_box(sidebar, tips_label->label);
    
    box *spacer = create_vbox(0, FALSE);
    spacer->expand = TRUE;
    update_box(spacer);
    add_to_box(sidebar, get_box_widget(spacer));
    
    drawing_area = gtk_drawing_area_new();
    g_signal_connect(drawing_area, "draw", G_CALLBACK(on_draw), NULL);
    g_signal_connect(drawing_area, "motion-notify-event", G_CALLBACK(on_mouse_move), NULL);
    g_signal_connect(drawing_area, "button-press-event", G_CALLBACK(on_mouse_button), NULL);
    g_signal_connect(drawing_area, "button-release-event", G_CALLBACK(on_mouse_release), NULL);
    g_signal_connect(drawing_area, "scroll-event", G_CALLBACK(on_scroll), NULL);
    gtk_widget_add_events(drawing_area, GDK_POINTER_MOTION_MASK | GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_SCROLL_MASK);
    
    add_to_box(main_hbox, get_box_widget(sidebar));
    add_to_box(main_hbox, drawing_area);
    add_to_window(main_window, get_box_widget(main_hbox));
    
    current_width = 1920;
    current_height = 1080;
    load_background();
    
    refresh_groups_list();
    refresh_predation_rules_list();
    
    animation_timeout_id = g_timeout_add(TIMEOUT_MS, animation_tick, NULL);
    
    display_window(main_window);
    
    gtk_window_fullscreen(GTK_WINDOW(main_window->win));
    
    MainStart();
    
    if (animation_timeout_id) g_source_remove(animation_timeout_id);
    for (int i = 0; i < group_count; i++) {
        if (groups[i].pixbuf_cache) g_object_unref(groups[i].pixbuf_cache);
        if (groups[i].surface) cairo_surface_destroy(groups[i].surface);
        if (groups[i].surface_flipped) cairo_surface_destroy(groups[i].surface_flipped);
        g_free(groups[i].image_path);
        g_free(groups[i].group_name);
    }
    if (background_surface) cairo_surface_destroy(background_surface);
    close_window(main_window);
    MainStart();
    
    g_free(sidebar);
    g_free(main_hbox);
    g_free(main_window);
    
    return 0;
}