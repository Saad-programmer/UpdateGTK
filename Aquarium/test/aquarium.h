/* aquarium.h - Enhanced with animation and image selection */
#ifndef AQUARIUM_H
#define AQUARIUM_H

#include "structures.h"
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <gdk/gdk.h>

#define MAX_FISH 100
#define MAX_GROUPS 20
#define AQUARIUM_WIDTH 1300
#define AQUARIUM_HEIGHT 700
#define FLEE_DURATION 3000
#define MOVEMENT_INTERVAL 33  // ~30 FPS for smoother animation
#define ANIMATION_INTERVAL 50
#define MAX_IMAGES 100

// Fish types
#define FISH_TYPE_NORMAL 0
#define FISH_TYPE_PREDATOR 1
#define FISH_TYPE_SHARK 2
#define FISH_TYPE_SPECIAL 3

// Animation states
#define ANIM_WATER_FLOW 0
#define ANIM_BUBBLES 1
#define ANIM_PLANTS 2
#define ANIM_LIGHTS 3

// Fish structure
typedef struct Fish {
    int id;
    char *image_path;
    char *name;
    int type;
    int predator_level;
    int size;
    float x, y;  // Use float for smoother movement
    float target_x, target_y;
    int direction;
    float speed;
    int health;
    int attack_power;
    int hunger;
    gboolean is_fleeing;
    gboolean is_attacking;
    guint flee_timeout_id;
    guint attack_timeout_id;
    struct Fish *next;
    struct Fish *prev;
    struct Fish *target_prey;
    // Animation
    float wing_angle;  // For fin movement
    float bob_offset;
} Fish;

// Group structure
typedef struct Group {
    int id;
    char name[50];
    int leader_id;
    Fish *members;
    int member_count;
    int color[3];
    int group_type;
    struct Group *next;
} Group;

// Custom fish image
typedef struct CustomFishImage {
    char *name;
    char *path;
    int type;
    int size;
    int predator_level;
    GdkPixbuf *pixbuf_right;
    GdkPixbuf *pixbuf_left;
    GdkPixbuf *pixbuf_right_animated;
    GdkPixbuf *pixbuf_left_animated;
} CustomFishImage;

// Animated background elements
typedef struct {
    float x, y;
    float speed;
    int size;
    float alpha;
} Bubble;

typedef struct {
    float x, y;
    float angle;
    float speed;
    int length;
} Seaweed;

// Aquarium state
typedef struct Aquarium {
    GtkWidget *drawing_area;
    Fish *all_fish[MAX_FISH];
    int fish_count;
    Group *groups;
    CustomFishImage *available_images[MAX_IMAGES];
    int image_count;
    int next_fish_id;
    int next_group_id;
    guint movement_timer;
    guint animation_timer;
    Fish *hovered_fish;
    Fish *selected_fish;
    
    // UI Elements
    GtkWidget *image_combo;
    GtkWidget *size_spinner;
    GtkWidget *level_spinner;
    GtkWidget *name_entry;
    GtkWidget *group_combo;
    GtkWidget *stats_label;
    GtkWidget *file_chooser_button;
    GtkWidget *preview_image;
    
    // Animation elements
    Bubble bubbles[50];
    Seaweed seaweeds[15];
    float water_ripple;
    float light_intensity;
    int frame_count;
    GdkPixbuf *background_pattern;
    GdkPixbuf *coral_image;
    GdkPixbuf *rocks_image;
    
    // Effects
    gboolean show_particles;
    struct {
        float x, y;
        int life;
    } particles[100];
} Aquarium;

// Function declarations
Aquarium* init_aquarium();
void load_available_images(Aquarium *aq);
void add_custom_fish_image(Aquarium *aq, const char *path, const char *name, 
                           int type, int size, int predator_level);
void add_fish_with_image(Aquarium *aq, CustomFishImage *img, const char *name, 
                         int size, int predator_level, int group_id);
void remove_fish(Aquarium *aq, Fish *fish);
void remove_last_fish(Aquarium *aq);
void merge_groups(Aquarium *aq, int group1_id, int group2_id);
void split_group(Aquarium *aq, int group_id);
void draw_aquarium(GtkWidget *widget, cairo_t *cr, gpointer data);
gboolean on_mouse_move(GtkWidget *widget, GdkEventMotion *event, gpointer data);
gboolean on_mouse_click(GtkWidget *widget, GdkEventButton *event, gpointer data);
gboolean flee_timeout_callback(gpointer data);
gboolean attack_timeout_callback(gpointer data);
void check_predator_attack(Aquarium *aq, Fish *predator);
void update_leader(Group *group);
void move_fish(Fish *fish, Aquarium *aq);
gboolean movement_timer_callback(gpointer data);
gboolean animation_timer_callback(gpointer data);
void cleanup_aquarium(Aquarium *aq);
void update_statistics(Aquarium *aq);
void refresh_group_combo(Aquarium *aq);
void init_animations(Aquarium *aq);
void draw_animated_background(Aquarium *aq, cairo_t *cr);
void add_particle_effect(Aquarium *aq, float x, float y);
void update_particles(Aquarium *aq);

#endif