// aquarium.h - Complete header file with all declarations

#ifndef AQUARIUM_H
#define AQUARIUM_H

#include "structures.h"
#include <math.h>
#include <time.h>
#include <gdk/gdk.h>

// ============================================================================
// CONSTANTS
// ============================================================================

#define MAX_FISH 500
#define MAX_GROUPS 50
#define MAX_PLANTS 100
#define MAX_DECORATIONS 50
#define MAX_PARTICLES 200
#define FRAME_INTERVAL 16
#define DAY_NIGHT_CYCLE_DURATION 60.0
#define WATER_QUALITY_DECAY 0.001
#define DEFAULT_WIDTH 1400
#define DEFAULT_HEIGHT 900

// ============================================================================
// ENUMERATIONS
// ============================================================================

typedef enum {
    DIRECTION_LEFT,
    DIRECTION_RIGHT
} FishDirection;

typedef enum {
    TYPE_PREY,
    TYPE_PREDATOR,
    TYPE_SCAVENGER
} FishType;

typedef enum {
    DIET_HERBIVORE,
    DIET_CARNIVORE,
    DIET_OMNIVORE
} DietType;

typedef enum {
    GENDER_MALE,
    GENDER_FEMALE
} Gender;

typedef enum {
    GOAL_IDLE,
    GOAL_SEARCH_FOOD,
    GOAL_ESCAPE,
    GOAL_FOLLOW_LEADER,
    GOAL_HUNT,
    GOAL_REST
} Goal;

typedef enum {
    STATUS_ALIVE,
    STATUS_DEAD,
    STATUS_HUNGRY,
    STATUS_SICK
} LifeStatus;

typedef enum {
    WEATHER_SUNNY,
    WEATHER_CLOUDY,
    WEATHER_RAINY,
    WEATHER_STORM
} WeatherType;

typedef enum {
    PARTICLE_BUBBLE,
    PARTICLE_FOOD,
    PARTICLE_SAND
} ParticleType;

// ============================================================================
// STRUCTURES
// ============================================================================

typedef struct Fish Fish;
typedef struct Group Group;
typedef struct Food Food;
typedef struct Plant Plant;
typedef struct Decoration Decoration;
typedef struct Particle Particle;
typedef struct WeatherSystem WeatherSystem;
typedef struct EcosystemStats EcosystemStats;
typedef struct Environment Environment;

struct Particle {
    float x, y;
    float vx, vy;
    float life;
    float max_life;
    ParticleType type;
    int active;
};

struct Plant {
    int id;
    float x, y;
    float size;
    float growth;
    char *species;
    int is_alive;
    struct Plant *next;
};

struct Decoration {
    int id;
    float x, y;
    char *type;
    struct Decoration *next;
};

struct WeatherSystem {
    WeatherType current_weather;
    float intensity;
    float wind_direction;
    float wind_strength;
};

struct EcosystemStats {
    float biodiversity_index;
    float water_quality;
    float temperature;
    float light_level;
    int total_predators;
    int total_prey;
    float birth_rate;
    float death_rate;
    float predation_rate;
};

struct Food {
    int id;
    float x, y;
    float energy;
    int is_alive;
    struct Food *next;
};

struct Fish {
    int id;
    char *species;
    char *image_path;
    GdkPixbuf *image_left;
    GdkPixbuf *image_right;
    
    float x, y;
    float vx, vy;
    float target_vx, target_vy;
    float size;
    float speed;
    
    FishType type;
    DietType diet;
    Gender gender;
    float health;
    float hunger;
    float energy;
    float age;
    float stress_level;
    float reproduction_timer;
    LifeStatus status;
    int is_alive;
    
    FishDirection direction;
    FishDirection image_facing;
    struct Group *group;
    int is_leader;
    int leader_order;
    
    Goal current_goal;
    float goal_timer;
    
    struct Fish *next;
    struct Fish *prev;
};

struct Group {
    int id;
    char *name;
    Fish *leader;
    Fish *members_head;
    Fish *members_tail;
    int member_count;
    float center_x, center_y;
    struct Group *next;
};

struct Environment {
    int width, height;
    Food *food_list;
    Plant *plant_list;
    Decoration *decoration_list;
    Particle particles[MAX_PARTICLES];
    int particle_count;
    WeatherSystem weather;
    EcosystemStats stats;
    float day_night_cycle;
    float wave_offset;
};

typedef struct {
    Fish *fish_list;
    Group *group_list;
    GtkWidget *drawing_area;
    GtkWidget *info_label;
    GtkWidget *status_bar;
    Environment env;
    int next_fish_id;
    int next_group_id;
    int next_plant_id;
    int next_decoration_id;
    int width, height;
    int is_running;
    
    int total_fish_created;
    int total_fish_dead;
    int total_eats;
    int total_births;
    float simulation_speed;
    
    Fish *selected_fish;
    int show_help;
    int show_grid;
    int show_stats_graph;
    int paused;
    int camera_follow;
    
    int sidebar_visible;
    GtkWidget *sidebar_revealer;
    
    guint animation_timer;
} Aquarium;

// ============================================================================
// GLOBAL VARIABLES
// ============================================================================

extern Aquarium *g_aquarium;

// ============================================================================
// FUNCTION DECLARATIONS
// ============================================================================

// Core functions
void init_aquarium(int width, int height);
void cleanup_aquarium(void);
void update_simulation(void);
gboolean animation_tick(gpointer data);
void create_aquarium_window(void);

// Utility functions
float clamp(float value, float min, float max);
float lerp(float a, float b, float t);
double get_current_time(void);
float wrap_distance(Fish *a, Fish *b);
void show_message(const char *msg);
void update_ui_info(void);
void cairo_round_rectangle(cairo_t *cr, double x, double y, double w, double h, double r);
void cairo_ellipse(cairo_t *cr, double x, double y, double rx, double ry);

// Environment functions
void update_environment(void);
void update_weather(void);
void update_day_night_cycle(void);
void update_water_quality(void);
void update_ecosystem_stats(void);
void update_particles(void);
void generate_particle(float x, float y, ParticleType type);
void spawn_food_at(float x, float y, float energy);
void spawn_plant(float x, float y, const char *species);
void spawn_decoration(float x, float y, const char *type);

// Fish management
Fish* create_fish(const char *species, const char *image_path, float x, float y,
                  float size, float speed, FishType type, DietType diet,
                  Gender gender, FishDirection image_facing);
void add_fish(Fish *fish);
void remove_fish(Fish *fish);
int count_alive_fish(void);
void load_fish_image(Fish *fish, const char *image_path);

// Health and behavior
void update_fish_health(Fish *fish);
void update_stress_level(Fish *fish);
void fish_die(Fish *fish);
void update_fish_movement(Fish *fish, float dt);
void update_fish_behavior(Fish *fish);
void apply_weather_effects(Fish *fish);
void apply_boundary_wrap(Fish *fish);

// Predator-prey
Fish* find_nearest_prey(Fish *predator);
Fish* find_nearest_predator(Fish *prey);
void handle_predation(Fish *predator, Fish *prey);
void check_predation(void);

// Breeding
void attempt_breeding(Fish *male, Fish *female);
void spawn_baby_fish(Fish *parent1, Fish *parent2);
void update_reproduction_timers(void);

// Group management
Group* create_group(const char *name, Fish *leader);
void add_fish_to_group(Group *group, Fish *fish);
void remove_fish_from_group(Fish *fish);
void delete_group(Group *group);
void update_group_formation(Group *group);
void promote_next_leader(Group *group);

// Drawing functions
gboolean draw_callback(GtkWidget *widget, cairo_t *cr, gpointer data);
void draw_water_background(cairo_t *cr);
void draw_waves(cairo_t *cr);
void draw_light_rays(cairo_t *cr);
void draw_bubbles(cairo_t *cr);
void draw_plants(cairo_t *cr);
void draw_decorations(cairo_t *cr);
void draw_fish(cairo_t *cr, Fish *fish);
void draw_stats_panel(cairo_t *cr);
void draw_graph_panel(cairo_t *cr);
void draw_weather_effects(cairo_t *cr);
void draw_ecosystem_panel(cairo_t *cr);
void draw_help_overlay(cairo_t *cr);
void draw_grid(cairo_t *cr);

// UI Callbacks
void on_add_fish_clicked(GtkWidget *widget, gpointer data);
void on_add_plant_clicked(GtkWidget *widget, gpointer data);
void on_add_decoration_clicked(GtkWidget *widget, gpointer data);
void on_create_group_clicked(GtkWidget *widget, gpointer data);
void on_add_to_group_clicked(GtkWidget *widget, gpointer data);
void on_remove_from_group_clicked(GtkWidget *widget, gpointer data);
void on_delete_group_clicked(GtkWidget *widget, gpointer data);
void on_delete_fish_clicked(GtkWidget *widget, gpointer data);
void on_view_group_clicked(GtkWidget *widget, gpointer data);
void on_toggle_help(GtkWidget *widget, gpointer data);
void on_toggle_grid(GtkWidget *widget, gpointer data);
void on_toggle_stats_graph(GtkWidget *widget, gpointer data);
void on_toggle_camera_follow(GtkWidget *widget, gpointer data);
void on_clear_simulation(GtkWidget *widget, gpointer data);
void on_adjust_speed(GtkWidget *widget, gpointer data);
void on_weather_change(GtkWidget *widget, gpointer data);
void on_save_html_clicked(GtkWidget *widget, gpointer data);
void on_load_html_clicked(GtkWidget *widget, gpointer data);
void on_fish_selected(Fish *fish);
void toggle_sidebar(GtkWidget *widget, gpointer data);
void on_window_configure(GtkWidget *widget, GdkEventConfigure *event, gpointer data);

// Event handlers
gboolean on_mouse_click(GtkWidget *widget, GdkEventButton *event, gpointer data);
gboolean on_key_press(GtkWidget *widget, GdkEventKey *event, gpointer data);

// Dialogs
void show_create_fish_dialog(void);
void on_fish_dialog_response(GtkDialog *dialog, gint response_id, gpointer data);

// Save/Load
void save_aquarium_as_html(const char *filename);
void load_aquarium_from_html(const char *filename);
char* extract_tag_content(const char *html, const char *tag, const char *end_boundary);

#endif