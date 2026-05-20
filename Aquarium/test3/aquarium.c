// aquarium.c - Complete with working image selection and icons
#include "aquarium.h"

Aquarium *g_aquarium = NULL;

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Cairo helper functions (declared in structures.c)

double get_current_time(void)
{
    return g_get_real_time() / 1000000.0;
}

int count_alive_fish(void)
{
    int count = 0;
    Fish *current = g_aquarium->fish_list;
    while (current)
    {
        if (current->is_alive)
            count++;
        current = current->next;
    }
    return count;
}

// Calculate wrap-aware distance between two fish
// Calculate wrap-aware distance for teleporting fish
float wrap_distance(Fish *a, Fish *b)
{
    float dx = a->x - b->x;
    float dy = a->y - b->y;

    // For wrap-around, we want the shortest distance considering teleportation
    if (dx > g_aquarium->width / 2)
    {
        dx = dx - g_aquarium->width;
    }
    else if (dx < -g_aquarium->width / 2)
    {
        dx = dx + g_aquarium->width;
    }

    if (dy > g_aquarium->height / 2)
    {
        dy = dy - g_aquarium->height;
    }
    else if (dy < -g_aquarium->height / 2)
    {
        dy = dy + g_aquarium->height;
    }

    return sqrt(dx * dx + dy * dy);
}

// Find nearest predator considering wrap-around
Fish *find_nearest_predator(Fish *prey)
{
    Fish *nearest = NULL;
    float nearest_dist = 200;

    Fish *current = g_aquarium->fish_list;
    while (current)
    {
        if (current->is_alive && current->type == TYPE_PREDATOR && current != prey)
        {
            float dist = wrap_distance(prey, current);
            if (dist < nearest_dist)
            {
                nearest_dist = dist;
                nearest = current;
            }
        }
        current = current->next;
    }
    return nearest;
}

void show_message(const char *msg)
{
    GtkWidget *dialog = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL,
                                               GTK_MESSAGE_INFO, GTK_BUTTONS_OK, "%s", msg);
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
}

// Create a button with icon and text
GtkWidget *create_icon_button(const char *icon_name, const char *label)
{
    GtkWidget *button = gtk_button_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    GtkWidget *icon = NULL;

    // Try to load icon from theme
    if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), icon_name))
    {
        icon = gtk_image_new_from_icon_name(icon_name, GTK_ICON_SIZE_BUTTON);
    }
    else
    {
        // Fallback to text emoji
        icon = gtk_label_new(icon_name);
    }

    GtkWidget *text = gtk_label_new(label);

    gtk_box_pack_start(GTK_BOX(box), icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), text, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(button), box);
    gtk_widget_show_all(box);

    return button;
}

// ============================================================================
// FISH MANAGEMENT
// ============================================================================

void load_fish_image(Fish *fish, const char *image_path)
{
    GdkPixbuf *original = NULL;

    // Try to load custom image if provided
    if (image_path && g_file_test(image_path, G_FILE_TEST_EXISTS))
    {
        GError *error = NULL;
        original = gdk_pixbuf_new_from_file(image_path, &error);
        if (error)
        {
            g_printerr("Error loading image: %s\n", error->message);
            g_error_free(error);
            original = NULL;
        }
    }

    // Create default image if custom loading failed
    if (!original)
    {
        int size = (int)fish->size;
        original = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, size, size);

        // Color based on type and diet
        guint32 color;
        if (fish->type == TYPE_PREDATOR)
        {
            color = 0xFF4444FF; // Red
        }
        else if (fish->diet == DIET_HERBIVORE)
        {
            color = 0x44FF44FF; // Green
        }
        else if (fish->diet == DIET_CARNIVORE)
        {
            color = 0xFF8844FF; // Orange
        }
        else
        {
            color = 0x4488FFFF; // Blue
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

    // Scale to fish size
    int target_w = (int)fish->size;
    int target_h = (int)(fish->size * 0.6);
    GdkPixbuf *scaled = gdk_pixbuf_scale_simple(original, target_w, target_h, GDK_INTERP_BILINEAR);

    if (fish->image_left)
        g_object_unref(fish->image_left);
    if (fish->image_right)
        g_object_unref(fish->image_right);

    fish->image_right = scaled;
    fish->image_left = gdk_pixbuf_flip(scaled, TRUE);
    g_object_ref(fish->image_left);

    g_object_unref(original);
}

// Wrap-around boundary behavior - fish reappear on opposite side

Fish *create_fish(const char *species, const char *image_path, float x, float y,
                  float size, float speed, FishType type, DietType diet,
                  Gender gender, FishDirection image_facing)
{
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
    fish->status = STATUS_ALIVE;
    fish->group = NULL;
    fish->is_leader = 0;
    fish->leader_order = -1;
    fish->current_goal = GOAL_IDLE;

    if (image_facing == DIRECTION_RIGHT)
    {
        fish->vx = speed * 0.8;
    }
    else
    {
        fish->vx = -speed * 0.8;
    }
    fish->vy = ((rand() % 100) - 50) / 50.0 * speed * 0.5;
    fish->target_vx = fish->vx;
    fish->target_vy = fish->vy;

    // Load custom image or create default
    load_fish_image(fish, image_path);

    g_aquarium->total_fish_created++;
    return fish;
}

void add_fish(Fish *fish)
{
    fish->next = g_aquarium->fish_list;
    if (g_aquarium->fish_list)
    {
        g_aquarium->fish_list->prev = fish;
    }
    g_aquarium->fish_list = fish;
    update_ui_info();
}

void remove_fish(Fish *fish)
{
    if (!fish->is_alive)
        return;

    if (fish->group)
    {
        remove_fish_from_group(fish);
    }

    if (fish->prev)
    {
        fish->prev->next = fish->next;
    }
    else
    {
        g_aquarium->fish_list = fish->next;
    }
    if (fish->next)
    {
        fish->next->prev = fish->prev;
    }

    fish->is_alive = 0;
    g_aquarium->total_fish_dead++;
    update_ui_info();

    if (g_aquarium->selected_fish == fish)
    {
        g_aquarium->selected_fish = NULL;
    }
}

// ============================================================================
// GROUP MANAGEMENT
// ============================================================================

Group *create_group(const char *name, Fish *leader)
{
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

void add_fish_to_group(Group *group, Fish *fish)
{
    if (!group || !fish)
        return;

    if (fish->group)
    {
        remove_fish_from_group(fish);
    }

    if (group->members_tail)
    {
        group->members_tail->next = fish;
        fish->prev = group->members_tail;
    }
    else
    {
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

void remove_fish_from_group(Fish *fish)
{
    if (!fish || !fish->group)
        return;

    Group *group = fish->group;

    if (fish->is_leader && group->member_count > 1)
    {
        promote_next_leader(group);
    }

    if (fish->prev)
    {
        fish->prev->next = fish->next;
    }
    else
    {
        group->members_head = fish->next;
    }
    if (fish->next)
    {
        fish->next->prev = fish->prev;
    }
    else
    {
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
    while (current)
    {
        current->leader_order = order++;
        current = current->next;
    }

    if (group->member_count == 0)
    {
        delete_group(group);
    }
    else
    {
        update_group_formation(group);
    }

    update_ui_info();
}

void delete_group(Group *group)
{
    if (!group)
        return;

    Fish *current = group->members_head;
    while (current)
    {
        Fish *next = current->next;
        current->group = NULL;
        current->is_leader = 0;
        current->leader_order = -1;
        current = next;
    }

    Group *prev = NULL;
    Group *curr = g_aquarium->group_list;
    while (curr)
    {
        if (curr == group)
        {
            if (prev)
            {
                prev->next = curr->next;
            }
            else
            {
                g_aquarium->group_list = curr->next;
            }
            g_free(group->name);
            free(group);
            break;
        }
        prev = curr;
        curr = curr->next;
    }

    update_ui_info();
}

void promote_next_leader(Group *group)
{
    if (!group || group->member_count <= 1)
        return;

    Fish *new_leader = group->members_head;
    if (!new_leader)
        return;

    group->leader = new_leader;
    new_leader->is_leader = 1;
    new_leader->leader_order = 0;

    Fish *current = new_leader->next;
    int order = 1;
    while (current)
    {
        current->leader_order = order++;
        current = current->next;
    }

    update_group_formation(group);
}

void update_group_formation(Group *group)
{
    if (!group || !group->leader)
        return;

    // Calculate group center with wrap-aware positions
    float sum_x = 0, sum_y = 0;
    Fish *current = group->members_head;
    while (current)
    {
        // Normalize positions for center calculation
        float px = current->x;
        float py = current->y;
        sum_x += px;
        sum_y += py;
        current = current->next;
    }
    group->center_x = sum_x / group->member_count;
    group->center_y = sum_y / group->member_count;

    // Position followers relative to leader (with wrap consideration)
    current = group->members_head;
    if (current)
        current = current->next;

    int index = 1;
    while (current)
    {
        // Calculate desired offset from leader
        float angle = (index * 0.7) * (current->leader_order % 2 == 0 ? 1 : -1);
        float offset_x = sin(angle) * 40;
        float offset_y = cos(angle) * 30 - 15;

        float target_x = group->leader->x + offset_x;
        float target_y = group->leader->y + offset_y;

        // Handle wrap-around for target calculation
        float dx = target_x - current->x;
        float dy = target_y - current->y;

        // Check if wrapping would be shorter
        if (fabs(dx) > g_aquarium->width / 2)
        {
            if (dx > 0)
                dx -= g_aquarium->width;
            else
                dx += g_aquarium->width;
        }
        if (fabs(dy) > g_aquarium->height / 2)
        {
            if (dy > 0)
                dy -= g_aquarium->height;
            else
                dy += g_aquarium->height;
        }

        float dist = sqrt(dx * dx + dy * dy);
        if (dist > 5)
        {
            current->target_vx = dx * 0.1;
            current->target_vy = dy * 0.1;
        }

        index++;
        current = current->next;
    }
}

// ============================================================================
// HEALTH AND MOVEMENT
// ============================================================================

void update_fish_health(Fish *fish)
{
    if (!fish->is_alive)
        return;

    fish->age += 0.01;
    fish->hunger += 0.01;
    fish->energy -= 0.005;

    if (fish->hunger > 80)
    {
        fish->health -= 0.5;
    }
    else if (fish->energy < 20)
    {
        fish->health -= 0.3;
    }
    else
    {
        fish->health += 0.1;
        if (fish->health > 100)
            fish->health = 100;
    }

    if (fish->health <= 0 || fish->hunger >= 100 || fish->age > 100)
    {
        fish_die(fish);
    }
}

void fish_die(Fish *fish)
{
    if (!fish->is_alive)
        return;

    fish->is_alive = 0;

    if (fish->group)
    {
        remove_fish_from_group(fish);
    }

    g_aquarium->total_fish_dead++;

    if (g_aquarium->selected_fish == fish)
    {
        g_aquarium->selected_fish = NULL;
    }
}

// Find nearest prey considering wrap-around
Fish *find_nearest_prey(Fish *predator)
{
    Fish *nearest = NULL;
    float nearest_dist = 200;

    Fish *current = g_aquarium->fish_list;
    while (current)
    {
        if (current->is_alive && current->type == TYPE_PREY && current != predator)
        {
            float dist = wrap_distance(predator, current);
            if (dist < nearest_dist && current->size < predator->size)
            {
                nearest_dist = dist;
                nearest = current;
            }
        }
        current = current->next;
    }
    return nearest;
}

void update_fish_movement(Fish *fish, float dt)
{
    if (!fish->is_alive)
        return;

    update_fish_health(fish);

    if (g_aquarium->paused)
        return;

    // Group following behavior
    if (fish->group && !fish->is_leader && fish->group->leader)
    {
        float dx = fish->group->leader->x - fish->x;
        float dy = fish->group->leader->y - fish->y;

        // Handle wrap-around for distance calculation
        if (fabs(dx) > g_aquarium->width / 2)
        {
            dx = (dx > 0) ? dx - g_aquarium->width : dx + g_aquarium->width;
        }
        if (fabs(dy) > g_aquarium->height / 2)
        {
            dy = (dy > 0) ? dy - g_aquarium->height : dy + g_aquarium->height;
        }

        float dist = sqrt(dx * dx + dy * dy);
        if (dist > 40)
        {
            fish->target_vx += dx * 0.02;
            fish->target_vy += dy * 0.02;
        }
    }

    // Random movement
    static double last_change = 0;
    double now = get_current_time();

    if (now - last_change > 2.0)
    {
        float angle = ((rand() % 60) - 30) * M_PI / 180.0;
        float speed = fish->speed;
        fish->target_vx = cos(angle) * speed;
        fish->target_vy = sin(angle) * speed * 0.5;

        // Ensure fish maintains facing direction
        if (fish->image_facing == DIRECTION_RIGHT && fish->target_vx < 0)
        {
            fish->target_vx = -fish->target_vx;
        }
        else if (fish->image_facing == DIRECTION_LEFT && fish->target_vx > 0)
        {
            fish->target_vx = -fish->target_vx;
        }

        last_change = now;
    }

    // Predator-prey behavior with wrap-aware targeting
    if (fish->type == TYPE_PREDATOR && fish->hunger > 40)
    {
        Fish *prey = find_nearest_prey(fish);
        if (prey)
        {
            float dx = prey->x - fish->x;
            float dy = prey->y - fish->y;

            // Handle wrap-around for targeting
            if (fabs(dx) > g_aquarium->width / 2)
            {
                dx = (dx > 0) ? dx - g_aquarium->width : dx + g_aquarium->width;
            }
            if (fabs(dy) > g_aquarium->height / 2)
            {
                dy = (dy > 0) ? dy - g_aquarium->height : dy + g_aquarium->height;
            }

            float dist = sqrt(dx * dx + dy * dy);
            if (dist > 10 && dist < 200)
            {
                fish->target_vx = (dx / dist) * fish->speed * 1.2;
                fish->target_vy = (dy / dist) * fish->speed * 0.8;
            }
        }
    }
    else if (fish->type == TYPE_PREY)
    {
        Fish *predator = find_nearest_predator(fish);
        if (predator)
        {
            float dx = fish->x - predator->x;
            float dy = fish->y - predator->y;

            // Handle wrap-around for fleeing
            if (fabs(dx) > g_aquarium->width / 2)
            {
                dx = (dx > 0) ? dx - g_aquarium->width : dx + g_aquarium->width;
            }
            if (fabs(dy) > g_aquarium->height / 2)
            {
                dy = (dy > 0) ? dy - g_aquarium->height : dy + g_aquarium->height;
            }

            float dist = sqrt(dx * dx + dy * dy);
            if (dist < 100 && dist > 5)
            {
                fish->target_vx = (dx / dist) * fish->speed * 1.5;
                fish->target_vy = (dy / dist) * fish->speed * 1.2;
            }
        }
    }

    // Apply velocity smoothing
    fish->vx = fish->vx * 0.92 + fish->target_vx * 0.08;
    fish->vy = fish->vy * 0.95 + fish->target_vy * 0.05;

    // Speed limiting
    float max_speed = fish->speed;
    float current_speed = sqrt(fish->vx * fish->vx + fish->vy * fish->vy);
    if (current_speed > max_speed)
    {
        fish->vx = fish->vx / current_speed * max_speed;
        fish->vy = fish->vy / current_speed * max_speed;
    }

    // Minimum forward speed
    float min_speed = fish->speed * 0.3;
    if (fish->image_facing == DIRECTION_RIGHT && fish->vx < min_speed)
    {
        fish->vx = min_speed;
    }
    else if (fish->image_facing == DIRECTION_LEFT && fish->vx > -min_speed)
    {
        fish->vx = -min_speed;
    }

    // Update position
    fish->x += fish->vx * dt * 60;
    fish->y += fish->vy * dt * 60;

    // Apply wrap-around (teleport when completely off screen)
    apply_boundary_wrap(fish);

    // Update facing direction
    fish->direction = fish->image_facing;

    // Reset target for next frame
    fish->target_vx = fish->vx;
    fish->target_vy = fish->vy;
}

// Check predation with wrap-aware hunting
void check_predation(void)
{
    Fish *current = g_aquarium->fish_list;
    while (current)
    {
        Fish *next = current->next;
        if (current->is_alive && current->type == TYPE_PREDATOR && current->hunger > 30)
        {
            Fish *prey = find_nearest_prey(current);
            if (prey)
            {
                float dist = wrap_distance(current, prey);

                // Check if touching (considering wrap)
                if (dist < (current->size + prey->size) / 2)
                {
                    current->hunger -= 30;
                    if (current->hunger < 0)
                        current->hunger = 0;
                    g_aquarium->total_eats++;
                    remove_fish(prey);
                }
            }
        }
        current = next;
    }
}

// Check if fish should be visible (not in transition)
int is_fish_visible(Fish *fish)
{
    int margin = (int)fish->size;
    // Fish is visible if any part is on screen
    return (fish->x + margin > 0 && fish->x - margin < g_aquarium->width &&
            fish->y + margin > 0 && fish->y - margin < g_aquarium->height);
}

void draw_fish(cairo_t *cr, Fish *fish)
{
    if (!fish->is_alive)
        return;

    // Only draw if fish is visible on screen
    if (!is_fish_visible(fish))
        return;

    GdkPixbuf *current_image = (fish->direction == DIRECTION_RIGHT) ? fish->image_right : fish->image_left;

    if (current_image)
    {
        int img_w = gdk_pixbuf_get_width(current_image);
        int img_h = gdk_pixbuf_get_height(current_image);
        float draw_x = fish->x - img_w / 2;
        float draw_y = fish->y - img_h / 2;

        // Selection highlight
        if (g_aquarium->selected_fish == fish)
        {
            cairo_set_source_rgba(cr, 1, 1, 0, 0.3);
            cairo_arc(cr, fish->x, fish->y, fish->size, 0, 2 * M_PI);
            cairo_fill(cr);
        }

        gdk_cairo_set_source_pixbuf(cr, current_image, draw_x, draw_y);
        cairo_paint(cr);

        // Leader crown
        if (fish->is_leader && fish->group && fish->group->member_count > 1)
        {
            cairo_set_source_rgb(cr, 1, 0.85, 0);
            cairo_move_to(cr, fish->x - 8, fish->y - img_h / 2 - 4);
            cairo_line_to(cr, fish->x, fish->y - img_h / 2 - 14);
            cairo_line_to(cr, fish->x + 8, fish->y - img_h / 2 - 4);
            cairo_fill(cr);
        }

        // Health bar (only draw if fish is on screen)
        float bar_width = fish->size;
        float bar_height = 4;
        float bar_x = fish->x - bar_width / 2;
        float bar_y = fish->y - fish->size / 2 - 8;

        cairo_set_source_rgba(cr, 0, 0, 0, 0.5);
        cairo_rectangle(cr, bar_x, bar_y, bar_width, bar_height);
        cairo_fill(cr);

        // Health color based on status
        if (fish->hunger > 70)
        {
            cairo_set_source_rgb(cr, 1, 0.6, 0);
        }
        else if (fish->health < 40)
        {
            cairo_set_source_rgb(cr, 0.8, 0.2, 0.2);
        }
        else
        {
            cairo_set_source_rgb(cr, 0.2, 0.8, 0.2);
        }
        cairo_rectangle(cr, bar_x, bar_y, bar_width * (fish->health / 100), bar_height);
        cairo_fill(cr);

        // Gender indicator
        if (fish->gender == GENDER_MALE)
        {
            cairo_set_source_rgb(cr, 0.3, 0.5, 1);
        }
        else
        {
            cairo_set_source_rgb(cr, 1, 0.4, 0.7);
        }
        cairo_arc(cr, fish->x - img_w / 2 - 3, fish->y - img_h / 2 + 5, 2, 0, 2 * M_PI);
        cairo_fill(cr);
    }
}
// ============================================================================
// PREDATOR-PREY
// ============================================================================

// ============================================================================
// SIMULATION LOOP
// ============================================================================

void update_simulation(void)
{
    static long long last_time = 0;
    long long current_time = g_get_real_time();

    float dt = (current_time - last_time) / 1000000.0;
    if (dt > 0.05)
        dt = 0.033;
    if (dt <= 0)
        dt = 0.016;

    last_time = current_time;

    Fish *current = g_aquarium->fish_list;
    while (current)
    {
        Fish *next = current->next;
        if (current->is_alive)
        {
            update_fish_movement(current, dt);
        }
        current = next;
    }

    check_predation();

    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

gboolean animation_tick(gpointer data)
{
    (void)data;
    if (g_aquarium && g_aquarium->is_running)
    {
        update_simulation();
    }
    return G_SOURCE_CONTINUE;
}

// ============================================================================
// DRAWING
// ============================================================================

void draw_water_background(cairo_t *cr)
{
    int w = g_aquarium->width;
    int h = g_aquarium->height;

    cairo_pattern_t *pattern = cairo_pattern_create_linear(0, 0, 0, h);
    cairo_pattern_add_color_stop_rgb(pattern, 0, 0.05, 0.15, 0.35);
    cairo_pattern_add_color_stop_rgb(pattern, 0.5, 0.03, 0.10, 0.25);
    cairo_pattern_add_color_stop_rgb(pattern, 1, 0.01, 0.05, 0.15);

    cairo_rectangle(cr, 0, 0, w, h);
    cairo_set_source(cr, pattern);
    cairo_fill(cr);
    cairo_pattern_destroy(pattern);

    cairo_set_source_rgb(cr, 0.76, 0.70, 0.50);
    cairo_rectangle(cr, 0, h - 50, w, 50);
    cairo_fill(cr);
}

void draw_stats_panel(cairo_t *cr)
{
    // Use regular rectangle instead of rounded
    cairo_set_source_rgba(cr, 0, 0, 0, 0.75);
    cairo_rectangle(cr, 10, 10, 260, 140);
    cairo_fill(cr);

    cairo_set_source_rgb(cr, 0.3, 0.8, 1);
    cairo_set_font_size(cr, 12);
    cairo_move_to(cr, 20, 30);
    cairo_show_text(cr, "🐠 AQUARIUM STATS");

    cairo_set_source_rgba(cr, 1, 1, 1, 0.8);
    cairo_set_font_size(cr, 10);

    char line[128];
    int y = 50;

    cairo_move_to(cr, 20, y);
    snprintf(line, sizeof(line), "Fish: %d | Groups: %d",
             count_alive_fish(),
             g_aquarium->group_list ? 1 : 0);
    cairo_show_text(cr, line);

    y += 20;
    cairo_move_to(cr, 20, y);
    snprintf(line, sizeof(line), "Created: %d | Dead: %d | Eats: %d",
             g_aquarium->total_fish_created, g_aquarium->total_fish_dead, g_aquarium->total_eats);
    cairo_show_text(cr, line);

    y += 20;
    cairo_move_to(cr, 20, y);
    snprintf(line, sizeof(line), "Status: %s", g_aquarium->paused ? "PAUSED" : "RUNNING");
    cairo_show_text(cr, line);

    if (g_aquarium->selected_fish)
    {
        y += 25;
        cairo_set_source_rgb(cr, 0.3, 0.8, 1);
        cairo_move_to(cr, 20, y);
        snprintf(line, sizeof(line), "Selected: %s (ID:%d)",
                 g_aquarium->selected_fish->species,
                 g_aquarium->selected_fish->id);
        cairo_show_text(cr, line);

        y += 18;
        cairo_set_source_rgba(cr, 1, 1, 1, 0.8);
        cairo_move_to(cr, 20, y);
        snprintf(line, sizeof(line), "Health: %.0f%% | %s",
                 g_aquarium->selected_fish->health,
                 g_aquarium->selected_fish->is_leader ? "LEADER" : "Follower");
        cairo_show_text(cr, line);
    }
}

void draw_grid(cairo_t *cr)
{
    if (!g_aquarium->show_grid)
        return;

    cairo_set_source_rgba(cr, 1, 1, 1, 0.1);
    cairo_set_line_width(cr, 1);

    for (int x = 0; x < g_aquarium->width; x += 50)
    {
        cairo_move_to(cr, x, 0);
        cairo_line_to(cr, x, g_aquarium->height);
        cairo_stroke(cr);
    }

    for (int y = 0; y < g_aquarium->height; y += 50)
    {
        cairo_move_to(cr, 0, y);
        cairo_line_to(cr, g_aquarium->width, y);
        cairo_stroke(cr);
    }
}

void draw_help_overlay(cairo_t *cr)
{
    if (!g_aquarium->show_help)
        return;

    cairo_set_source_rgba(cr, 0, 0, 0, 0.85);
    cairo_rectangle(cr, 0, 0, g_aquarium->width, g_aquarium->height);
    cairo_fill(cr);

    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_set_font_size(cr, 12);

    const char *help[] = {
        "═══════════════════════════════════════════════════════",
        "                 AQUARIUM CONTROLS",
        "═══════════════════════════════════════════════════════",
        "",
        "FISH MANAGEMENT:",
        "   • Click any fish to select it",
        "   • 'Add Fish' - Create new fish with custom image",
        "   • 'Delete Selected' - Remove selected fish",
        "   • 'Clear All' - Remove all fish and groups",
        "",
        "GROUP MANAGEMENT:",
        "   • 'Create Group' - Form new group (selected fish = leader)",
        "   • 'Add to Group' - Add selected fish to a group",
        "   • 'Remove from Group' - Remove fish from its group",
        "   • 'Delete Group' - Disband entire group",
        "   • 'View Group' - See group members",
        "",
        "KEYBOARD SHORTCUTS:",
        "   • SPACE - Pause/Resume",
        "   • G - Toggle grid",
        "   • H - Hide/Show help",
        "   • C - Clear all fish",
        "   • ESC - Clear selection",
        "",
        "═══════════════════════════════════════════════════════",
        NULL};

    int y = 50;
    for (int i = 0; help[i] != NULL; i++)
    {
        cairo_move_to(cr, 50, y);
        cairo_show_text(cr, help[i]);
        y += 22;
    }
}

gboolean draw_callback(GtkWidget *widget, cairo_t *cr, gpointer data)
{
    (void)data;
    if (!g_aquarium)
        return FALSE;

    GtkAllocation alloc;
    gtk_widget_get_allocation(widget, &alloc);
    g_aquarium->width = alloc.width;
    g_aquarium->height = alloc.height;

    cairo_set_antialias(cr, CAIRO_ANTIALIAS_GOOD);

    draw_water_background(cr);
    draw_grid(cr);

    // Draw all visible fish
    Fish *current = g_aquarium->fish_list;
    while (current)
    {
        if (current->is_alive)
        {
            draw_fish(cr, current);
        }
        current = current->next;
    }

    draw_stats_panel(cr);
    draw_help_overlay(cr);

    return FALSE;
}
// ============================================================================
// UI CALLBACKS
// ============================================================================

void update_ui_info(void)
{
    char info[512];
    snprintf(info, sizeof(info),
             "🐟 Fish: %d alive | 👥 Groups: %d | 🎂 Born: %d | 💀 Dead: %d | 🍽️ Eats: %d",
             count_alive_fish(),
             g_aquarium->group_list ? 1 : 0,
             g_aquarium->total_fish_created,
             g_aquarium->total_fish_dead,
             g_aquarium->total_eats);

    gtk_label_set_text(GTK_LABEL(g_aquarium->info_label), info);
}

void on_fish_selected(Fish *fish)
{
    g_aquarium->selected_fish = fish;
    update_ui_info();
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

// Image selection callback
void on_image_selected(GtkFileChooserButton *button, gpointer data)
{
    char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(button));
    if (filename)
    {
        // Store the selected filename in the dialog's data
        g_object_set_data(G_OBJECT(button), "selected_image", g_strdup(filename));
        g_free(filename);
    }
}

// ============================================================================
// FISH DIALOG WITH IMAGE PICKER
// ============================================================================

GtkWidget *create_fish_dialog(void)
{
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Add New Fish",
                                                    NULL, GTK_DIALOG_MODAL,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_Add", GTK_RESPONSE_ACCEPT, NULL);

    gtk_window_set_default_size(GTK_WINDOW(dialog), 450, 600);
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
    GtkWidget *size_label = gtk_label_new("Size (20-60 pixels):");
    gtk_widget_set_halign(size_label, GTK_ALIGN_START);
    GtkWidget *size_spin = gtk_spin_button_new_with_range(20, 60, 5);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(size_spin), 30);
    gtk_grid_attach(GTK_GRID(grid), size_label, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), size_spin, 1, row, 1, 1);
    row++;

    // Speed
    GtkWidget *speed_label = gtk_label_new("Speed (1-5):");
    gtk_widget_set_halign(speed_label, GTK_ALIGN_START);
    GtkWidget *speed_spin = gtk_spin_button_new_with_range(1, 5, 0.5);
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

    // Image Facing
    GtkWidget *facing_label = gtk_label_new("Image Facing:");
    gtk_widget_set_halign(facing_label, GTK_ALIGN_START);
    GtkWidget *facing_combo = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(facing_combo), "→ Right");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(facing_combo), "← Left");
    gtk_combo_box_set_active(GTK_COMBO_BOX(facing_combo), 0);
    gtk_grid_attach(GTK_GRID(grid), facing_label, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), facing_combo, 1, row, 1, 1);
    row++;

    // Image selection
    GtkWidget *image_label = gtk_label_new("Custom Image (optional):");
    gtk_widget_set_halign(image_label, GTK_ALIGN_START);
    GtkWidget *image_button = gtk_file_chooser_button_new("Select PNG Image", GTK_FILE_CHOOSER_ACTION_OPEN);

    // Add image filter for PNG files
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "PNG Images");
    gtk_file_filter_add_pattern(filter, "*.png");
    gtk_file_filter_add_pattern(filter, "*.PNG");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(image_button), filter);

    gtk_grid_attach(GTK_GRID(grid), image_label, 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), image_button, 1, row, 1, 1);
    row++;

    // Preview label
    GtkWidget *preview_label = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(preview_label), "<span size='small' foreground='#7f8c8d'>💡 Tip: PNG images with transparency work best</span>");
    gtk_grid_attach(GTK_GRID(grid), preview_label, 0, row, 2, 1);

    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), grid);
    gtk_widget_show_all(dialog);

    // Store widgets in dialog data
    g_object_set_data(G_OBJECT(dialog), "species", species_entry);
    g_object_set_data(G_OBJECT(dialog), "size", size_spin);
    g_object_set_data(G_OBJECT(dialog), "speed", speed_spin);
    g_object_set_data(G_OBJECT(dialog), "type", type_combo);
    g_object_set_data(G_OBJECT(dialog), "diet", diet_combo);
    g_object_set_data(G_OBJECT(dialog), "gender", gender_combo);
    g_object_set_data(G_OBJECT(dialog), "facing", facing_combo);
    g_object_set_data(G_OBJECT(dialog), "image", image_button);

    g_signal_connect(dialog, "response", G_CALLBACK(on_fish_dialog_response), NULL);

    return dialog;
}

void on_fish_dialog_response(GtkDialog *dialog, gint response_id, gpointer data)
{
    (void)data;
    if (response_id == GTK_RESPONSE_ACCEPT)
    {
        const char *species = gtk_entry_get_text(g_object_get_data(G_OBJECT(dialog), "species"));
        float size = gtk_spin_button_get_value(g_object_get_data(G_OBJECT(dialog), "size"));
        float speed = gtk_spin_button_get_value(g_object_get_data(G_OBJECT(dialog), "speed"));

        int type_idx = gtk_combo_box_get_active(g_object_get_data(G_OBJECT(dialog), "type"));
        FishType type = type_idx == 1 ? TYPE_PREDATOR : TYPE_PREY;

        int diet_idx = gtk_combo_box_get_active(g_object_get_data(G_OBJECT(dialog), "diet"));
        DietType diet = diet_idx == 0 ? DIET_HERBIVORE : (diet_idx == 1 ? DIET_CARNIVORE : DIET_OMNIVORE);

        int gender_idx = gtk_combo_box_get_active(g_object_get_data(G_OBJECT(dialog), "gender"));
        Gender gender = gender_idx == 0 ? GENDER_MALE : GENDER_FEMALE;

        int facing_idx = gtk_combo_box_get_active(g_object_get_data(G_OBJECT(dialog), "facing"));
        FishDirection facing = facing_idx == 0 ? DIRECTION_RIGHT : DIRECTION_LEFT;

        // Get selected image path
        char *image_path = gtk_file_chooser_get_filename(g_object_get_data(G_OBJECT(dialog), "image"));

        float x = 100 + rand() % (g_aquarium->width - 200);
        float y = 100 + rand() % (g_aquarium->height - 200);

        Fish *new_fish = create_fish(species, image_path, x, y, size, speed, type, diet, gender, facing);
        add_fish(new_fish);

        char msg[256];
        snprintf(msg, sizeof(msg), "✅ Added %s (ID: %d)%s",
                 species, new_fish->id,
                 image_path ? " with custom image" : "");
        show_message(msg);

        if (image_path)
            g_free(image_path);

        gtk_widget_queue_draw(g_aquarium->drawing_area);
    }
}

// ============================================================================
// GROUP DIALOG
// ============================================================================

GtkWidget *create_group_dialog(void)
{
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Create Group",
                                                    NULL, GTK_DIALOG_MODAL,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_Create", GTK_RESPONSE_ACCEPT, NULL);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 20);

    GtkWidget *name_label = gtk_label_new("Group Name:");
    GtkWidget *name_entry = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(name_entry), "School");
    gtk_grid_attach(GTK_GRID(grid), name_label, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), name_entry, 1, 0, 1, 1);

    GtkWidget *info_label = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(info_label), "<span size='small'>👑 Selected fish will become the group leader</span>");
    gtk_grid_attach(GTK_GRID(grid), info_label, 0, 1, 2, 1);

    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), grid);
    gtk_widget_show_all(dialog);

    g_object_set_data(G_OBJECT(dialog), "group_name", name_entry);

    g_signal_connect(dialog, "response", G_CALLBACK(on_group_dialog_response), NULL);

    return dialog;
}

void on_group_dialog_response(GtkDialog *dialog, gint response_id, gpointer data)
{
    (void)data;
    if (response_id == GTK_RESPONSE_ACCEPT && g_aquarium->selected_fish)
    {
        const char *name = gtk_entry_get_text(g_object_get_data(G_OBJECT(dialog), "group_name"));
        create_group(name, g_aquarium->selected_fish);
        show_message("✅ Group created!");
        update_ui_info();
        gtk_widget_queue_draw(g_aquarium->drawing_area);
    }
}

// ============================================================================
// OTHER UI CALLBACKS
// ============================================================================

void on_add_fish_clicked(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    GtkWidget *dialog = create_fish_dialog();
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
}

void on_create_group_clicked(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    if (!g_aquarium->selected_fish)
    {
        show_message("Please select a fish to be the group leader first!");
        return;
    }

    if (g_aquarium->selected_fish->group)
    {
        show_message("This fish is already in a group! Remove it first.");
        return;
    }

    GtkWidget *dialog = create_group_dialog();
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
}

void on_add_to_group_clicked(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    if (!g_aquarium->selected_fish)
    {
        show_message("Please select a fish first!");
        return;
    }

    if (g_aquarium->selected_fish->group)
    {
        show_message("Fish is already in a group! Remove it first.");
        return;
    }

    if (!g_aquarium->group_list)
    {
        show_message("No groups available! Create a group first.");
        return;
    }

    GtkWidget *dialog = gtk_dialog_new_with_buttons("Add to Group",
                                                    NULL, GTK_DIALOG_MODAL,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_Add", GTK_RESPONSE_ACCEPT, NULL);

    GtkWidget *combo = gtk_combo_box_text_new();
    Group *group = g_aquarium->group_list;
    while (group)
    {
        char name[128];
        snprintf(name, sizeof(name), "Group %d: %s (%d fish)", group->id, group->name, group->member_count);
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), name);
        group = group->next;
    }

    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), combo);
    gtk_widget_show_all(dialog);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
    {
        int index = gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
        if (index >= 0)
        {
            group = g_aquarium->group_list;
            for (int i = 0; i < index && group; i++)
                group = group->next;
            if (group)
            {
                add_fish_to_group(group, g_aquarium->selected_fish);
                show_message("✅ Fish added to group!");
            }
        }
    }
    gtk_widget_destroy(dialog);
}

void on_remove_from_group_clicked(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    if (!g_aquarium->selected_fish)
    {
        show_message("Please select a fish first!");
        return;
    }

    if (!g_aquarium->selected_fish->group)
    {
        show_message("Fish is not in any group!");
        return;
    }

    remove_fish_from_group(g_aquarium->selected_fish);
    show_message("✅ Fish removed from group!");
}

void on_delete_group_clicked(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    if (!g_aquarium->group_list)
    {
        show_message("No groups to delete!");
        return;
    }

    GtkWidget *dialog = gtk_dialog_new_with_buttons("Delete Group",
                                                    NULL, GTK_DIALOG_MODAL,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_Delete", GTK_RESPONSE_ACCEPT, NULL);

    GtkWidget *combo = gtk_combo_box_text_new();
    Group *group = g_aquarium->group_list;
    while (group)
    {
        char name[128];
        snprintf(name, sizeof(name), "Group %d: %s (%d fish)", group->id, group->name, group->member_count);
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), name);
        group = group->next;
    }

    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), combo);
    gtk_widget_show_all(dialog);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
    {
        int index = gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
        if (index >= 0)
        {
            group = g_aquarium->group_list;
            for (int i = 0; i < index && group; i++)
                group = group->next;
            if (group)
            {
                delete_group(group);
                show_message("✅ Group deleted!");
            }
        }
    }
    gtk_widget_destroy(dialog);
}

void on_delete_fish_clicked(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    if (!g_aquarium->selected_fish)
    {
        show_message("Please select a fish to delete!");
        return;
    }

    char msg[256];
    snprintf(msg, sizeof(msg), "Delete %s (ID: %d)?",
             g_aquarium->selected_fish->species, g_aquarium->selected_fish->id);

    GtkWidget *dialog = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL,
                                               GTK_MESSAGE_QUESTION, GTK_BUTTONS_YES_NO, "%s", msg);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_YES)
    {
        remove_fish(g_aquarium->selected_fish);
        g_aquarium->selected_fish = NULL;
        show_message("✅ Fish deleted!");
    }
    gtk_widget_destroy(dialog);
}

void on_view_group_clicked(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    if (!g_aquarium->selected_fish || !g_aquarium->selected_fish->group)
    {
        show_message("Selected fish is not in a group!");
        return;
    }

    Group *group = g_aquarium->selected_fish->group;
    char msg[1024];
    snprintf(msg, sizeof(msg),
             "📊 GROUP INFO\n\n"
             "Name: %s (ID: %d)\n"
             "Leader: %s (ID: %d) 👑\n"
             "Total Members: %d fish\n\n"
             "━━━ MEMBERS LIST ━━━\n",
             group->name, group->id,
             group->leader->species, group->leader->id,
             group->member_count);

    char members[512] = "";
    Fish *current = group->members_head;
    int member_num = 1;
    while (current)
    {
        char member[128];
        snprintf(member, sizeof(member), "%d. %s (ID: %d) %s\n",
                 member_num++, current->species, current->id,
                 current->is_leader ? "👑 LEADER" : "");
        strcat(members, member);
        current = current->next;
    }
    strcat(msg, members);

    show_message(msg);
}

void on_toggle_help(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    g_aquarium->show_help = !g_aquarium->show_help;
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

void on_toggle_grid(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    g_aquarium->show_grid = !g_aquarium->show_grid;
    gtk_widget_queue_draw(g_aquarium->drawing_area);
}

void on_clear_simulation(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    GtkWidget *dialog = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL,
                                               GTK_MESSAGE_QUESTION, GTK_BUTTONS_YES_NO,
                                               "⚠️ Clear all fish and groups? This cannot be undone!");

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_YES)
    {
        Fish *current = g_aquarium->fish_list;
        while (current)
        {
            Fish *next = current->next;
            g_free(current->species);
            if (current->image_path)
                g_free(current->image_path);
            if (current->image_left)
                g_object_unref(current->image_left);
            if (current->image_right)
                g_object_unref(current->image_right);
            g_free(current);
            current = next;
        }

        Group *group = g_aquarium->group_list;
        while (group)
        {
            Group *next = group->next;
            g_free(group->name);
            free(group);
            group = next;
        }

        g_aquarium->fish_list = NULL;
        g_aquarium->group_list = NULL;
        g_aquarium->selected_fish = NULL;
        g_aquarium->next_fish_id = 1;
        g_aquarium->next_group_id = 1;
        g_aquarium->total_fish_created = 0;
        g_aquarium->total_fish_dead = 0;
        g_aquarium->total_eats = 0;

        show_message("✅ Simulation cleared!");
        update_ui_info();
        gtk_widget_queue_draw(g_aquarium->drawing_area);
    }
    gtk_widget_destroy(dialog);
}

gboolean on_mouse_click(GtkWidget *widget, GdkEventButton *event, gpointer data)
{
    (void)widget;
    (void)data;

    if (event->button == 1)
    {
        Fish *current = g_aquarium->fish_list;
        Fish *closest = NULL;
        float min_dist = 30;

        while (current)
        {
            if (current->is_alive)
            {
                float dx = current->x - event->x;
                float dy = current->y - event->y;
                float dist = sqrt(dx * dx + dy * dy);
                if (dist < min_dist)
                {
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

gboolean on_key_press(GtkWidget *widget, GdkEventKey *event, gpointer data)
{
    (void)widget;
    (void)data;

    switch (event->keyval)
    {
    case GDK_KEY_space:
        g_aquarium->paused = !g_aquarium->paused;
        show_message(g_aquarium->paused ? "⏸ Paused" : "▶ Resumed");
        return TRUE;
    case GDK_KEY_g:
    case GDK_KEY_G:
        on_toggle_grid(NULL, NULL);
        return TRUE;
    case GDK_KEY_h:
    case GDK_KEY_H:
        on_toggle_help(NULL, NULL);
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

// ============================================================================
// INITIALIZATION
// ============================================================================

void init_aquarium(int width, int height)
{
    g_aquarium = malloc(sizeof(Aquarium));
    memset(g_aquarium, 0, sizeof(Aquarium));

    g_aquarium->width = width;
    g_aquarium->height = height;
    g_aquarium->is_running = 1;
    g_aquarium->next_fish_id = 1;
    g_aquarium->next_group_id = 1;
    g_aquarium->total_fish_created = 0;
    g_aquarium->total_fish_dead = 0;
    g_aquarium->total_eats = 0;
    g_aquarium->show_help = 1;
    g_aquarium->show_grid = 0;
    g_aquarium->paused = 0;
    g_aquarium->selected_fish = NULL;
    g_aquarium->fish_list = NULL;
    g_aquarium->group_list = NULL;

    srand(time(NULL));

    g_aquarium->animation_timer = g_timeout_add(FRAME_INTERVAL, animation_tick, NULL);
}

void create_aquarium_window(void)
{
    ProgramStart();

    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(window), 1400, 900);
    gtk_window_set_title(GTK_WINDOW(window), "🐠 Aquarium Simulator - Group Management System");
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);

    // Apply CSS for better button styling
    GtkCssProvider *css_provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css_provider,
                                    "button { margin: 2px; padding: 5px 10px; border-radius: 5px; }"
                                    "button:hover { background-color: #3498db; }"
                                    "#info-bar { background-color: #2c3e50; color: white; padding: 8px; }"
                                    "#status-bar { background-color: #34495e; color: #bdc3c7; padding: 5px; font-size: 11px; }",
                                    -1, NULL);

    GtkStyleContext *context = gtk_widget_get_style_context(window);
    gtk_style_context_add_provider(context, GTK_STYLE_PROVIDER(css_provider),
                                   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    GtkWidget *main_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(window), main_vbox);

    // Toolbar
    GtkWidget *toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    gtk_widget_set_margin_start(toolbar, 10);
    gtk_widget_set_margin_end(toolbar, 10);
    gtk_widget_set_margin_top(toolbar, 5);
    gtk_widget_set_margin_bottom(toolbar, 5);

    // Create buttons with text labels (icons may not show, so use text)
    GtkWidget *add_btn = gtk_button_new_with_label("➕ Add Fish");
    GtkWidget *delete_btn = gtk_button_new_with_label("🗑 Delete Selected");
    GtkWidget *clear_btn = gtk_button_new_with_label("🗑 Clear All");
    GtkWidget *create_group_btn = gtk_button_new_with_label("👥 Create Group");
    GtkWidget *add_to_group_btn = gtk_button_new_with_label("➕ Add to Group");
    GtkWidget *remove_from_group_btn = gtk_button_new_with_label("➖ Remove from Group");
    GtkWidget *delete_group_btn = gtk_button_new_with_label("❌ Delete Group");
    GtkWidget *view_group_btn = gtk_button_new_with_label("👁️ View Group");
    GtkWidget *grid_btn = gtk_button_new_with_label("📊 Grid");
    GtkWidget *help_btn = gtk_button_new_with_label("❓ Help");

    // Connect signals
    g_signal_connect(add_btn, "clicked", G_CALLBACK(on_add_fish_clicked), NULL);
    g_signal_connect(delete_btn, "clicked", G_CALLBACK(on_delete_fish_clicked), NULL);
    g_signal_connect(clear_btn, "clicked", G_CALLBACK(on_clear_simulation), NULL);
    g_signal_connect(create_group_btn, "clicked", G_CALLBACK(on_create_group_clicked), NULL);
    g_signal_connect(add_to_group_btn, "clicked", G_CALLBACK(on_add_to_group_clicked), NULL);
    g_signal_connect(remove_from_group_btn, "clicked", G_CALLBACK(on_remove_from_group_clicked), NULL);
    g_signal_connect(delete_group_btn, "clicked", G_CALLBACK(on_delete_group_clicked), NULL);
    g_signal_connect(view_group_btn, "clicked", G_CALLBACK(on_view_group_clicked), NULL);
    g_signal_connect(grid_btn, "clicked", G_CALLBACK(on_toggle_grid), NULL);
    g_signal_connect(help_btn, "clicked", G_CALLBACK(on_toggle_help), NULL);

    // Pack buttons
    gtk_box_pack_start(GTK_BOX(toolbar), add_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(toolbar), delete_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(toolbar), clear_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(toolbar), gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 10);
    gtk_box_pack_start(GTK_BOX(toolbar), create_group_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(toolbar), add_to_group_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(toolbar), remove_from_group_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(toolbar), delete_group_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(toolbar), view_group_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(toolbar), gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 10);
    gtk_box_pack_end(GTK_BOX(toolbar), help_btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(toolbar), grid_btn, FALSE, FALSE, 0);
    // Add after existing buttons
    GtkWidget *save_btn = gtk_button_new_with_label("💾 Save");
    GtkWidget *load_btn = gtk_button_new_with_label("📂 Load");
    GtkWidget *new_btn = gtk_button_new_with_label("🆕 New");

    g_signal_connect(save_btn, "clicked", G_CALLBACK(on_save_session_clicked), NULL);
    g_signal_connect(load_btn, "clicked", G_CALLBACK(on_load_session_clicked), NULL);
    g_signal_connect(new_btn, "clicked", G_CALLBACK(on_new_session_clicked), NULL);

    // Add to toolbar (example placement)
    gtk_box_pack_end(GTK_BOX(toolbar), save_btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(toolbar), load_btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(toolbar), new_btn, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(main_vbox), toolbar, FALSE, FALSE, 0);

    // Info bar
    GtkWidget *info_box = gtk_event_box_new();
    gtk_widget_set_name(info_box, "info-bar");
    g_aquarium->info_label = gtk_label_new("🐠 Aquarium Simulator - Click on fish to select");
    gtk_container_add(GTK_CONTAINER(info_box), g_aquarium->info_label);
    gtk_box_pack_start(GTK_BOX(main_vbox), info_box, FALSE, FALSE, 0);

    // Drawing area
    g_aquarium->drawing_area = gtk_drawing_area_new();
    gtk_widget_set_hexpand(g_aquarium->drawing_area, TRUE);
    gtk_widget_set_vexpand(g_aquarium->drawing_area, TRUE);

    g_signal_connect(g_aquarium->drawing_area, "draw", G_CALLBACK(draw_callback), NULL);
    g_signal_connect(g_aquarium->drawing_area, "button-press-event", G_CALLBACK(on_mouse_click), NULL);
    g_signal_connect(window, "key-press-event", G_CALLBACK(on_key_press), NULL);

    gtk_widget_add_events(g_aquarium->drawing_area, GDK_BUTTON_PRESS_MASK);

    gtk_box_pack_start(GTK_BOX(main_vbox), g_aquarium->drawing_area, TRUE, TRUE, 0);

    // Status bar
    GtkWidget *status_box = gtk_event_box_new();
    gtk_widget_set_name(status_box, "status-bar");
    g_aquarium->status_bar = gtk_label_new("💡 Tips: Click on fish to select | SPACE to pause | H for help | C to clear");
    gtk_container_add(GTK_CONTAINER(status_box), g_aquarium->status_bar);
    gtk_box_pack_start(GTK_BOX(main_vbox), status_box, FALSE, FALSE, 0);

    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    gtk_widget_show_all(window);

    MainStart();
    cleanup_aquarium();
}

void cleanup_aquarium(void)
{
    if (!g_aquarium)
        return;

    if (g_aquarium->animation_timer)
    {
        g_source_remove(g_aquarium->animation_timer);
    }

    Fish *fish = g_aquarium->fish_list;
    while (fish)
    {
        Fish *next = fish->next;
        g_free(fish->species);
        if (fish->image_path)
            g_free(fish->image_path);
        if (fish->image_left)
            g_object_unref(fish->image_left);
        if (fish->image_right)
            g_object_unref(fish->image_right);
        g_free(fish);
        fish = next;
    }

    Group *group = g_aquarium->group_list;
    while (group)
    {
        Group *next = group->next;
        g_free(group->name);
        free(group);
        group = next;
    }

    free(g_aquarium);
    g_aquarium = NULL;
}

// Add to structures.c - Cairo helper functions
void cairo_round_rectangle(cairo_t *cr, double x, double y, double w, double h, double r)
{
    cairo_move_to(cr, x + r, y);
    cairo_line_to(cr, x + w - r, y);
    cairo_curve_to(cr, x + w, y, x + w, y, x + w, y + r);
    cairo_line_to(cr, x + w, y + h - r);
    cairo_curve_to(cr, x + w, y + h, x + w, y + h, x + w - r, y + h);
    cairo_line_to(cr, x + r, y + h);
    cairo_curve_to(cr, x, y + h, x, y + h, x, y + h - r);
    cairo_line_to(cr, x, y + r);
    cairo_curve_to(cr, x, y, x, y, x + r, y);
    cairo_close_path(cr);
}

// Wrap-around boundary behavior - creates infinite aquarium effect
// Smooth wrap-around - fish disappears at edge and appears on opposite side
void apply_boundary_wrap(Fish *fish)
{
    int margin = (int)fish->size;

    // Horizontal wrap - when fish goes completely off one side, appear on the other
    if (fish->x + margin < 0)
    {
        // Completely off left edge - reappear on right
        fish->x = g_aquarium->width + margin;
    }
    else if (fish->x - margin > g_aquarium->width)
    {
        // Completely off right edge - reappear on left
        fish->x = -margin;
    }

    // Vertical wrap - when fish goes completely off top/bottom
    if (fish->y + margin < 0)
    {
        // Completely off top - reappear at bottom
        fish->y = g_aquarium->height + margin;
    }
    else if (fish->y - margin > g_aquarium->height)
    {
        // Completely off bottom - reappear at top
        fish->y = -margin;
    }
}

// ============================================================================
// SAVE/LOAD FUNCTIONALITY
// ============================================================================

// Save current aquarium state to JSON file
void save_aquarium_session(const char *filename)
{
    struct json_object *root = json_object_new_object();
    struct json_object *fish_array = json_object_new_array();
    struct json_object *groups_array = json_object_new_array();

    // Save metadata
    json_object_object_add(root, "version", json_object_new_int(1));
    json_object_object_add(root, "total_fish_created", json_object_new_int(g_aquarium->total_fish_created));
    json_object_object_add(root, "total_fish_dead", json_object_new_int(g_aquarium->total_fish_dead));
    json_object_object_add(root, "total_eats", json_object_new_int(g_aquarium->total_eats));
    json_object_object_add(root, "next_fish_id", json_object_new_int(g_aquarium->next_fish_id));
    json_object_object_add(root, "next_group_id", json_object_new_int(g_aquarium->next_group_id));
    json_object_object_add(root, "width", json_object_new_int(g_aquarium->width));
    json_object_object_add(root, "height", json_object_new_int(g_aquarium->height));
    json_object_object_add(root, "paused", json_object_new_boolean(g_aquarium->paused));

    // Save all fish
    Fish *fish = g_aquarium->fish_list;
    while (fish)
    {
        if (fish->is_alive)
        {
            struct json_object *fish_obj = json_object_new_object();

            json_object_object_add(fish_obj, "id", json_object_new_int(fish->id));
            json_object_object_add(fish_obj, "species", json_object_new_string(fish->species));
            json_object_object_add(fish_obj, "x", json_object_new_double(fish->x));
            json_object_object_add(fish_obj, "y", json_object_new_double(fish->y));
            json_object_object_add(fish_obj, "vx", json_object_new_double(fish->vx));
            json_object_object_add(fish_obj, "vy", json_object_new_double(fish->vy));
            json_object_object_add(fish_obj, "size", json_object_new_double(fish->size));
            json_object_object_add(fish_obj, "speed", json_object_new_double(fish->speed));
            json_object_object_add(fish_obj, "type", json_object_new_int(fish->type));
            json_object_object_add(fish_obj, "diet", json_object_new_int(fish->diet));
            json_object_object_add(fish_obj, "gender", json_object_new_int(fish->gender));
            json_object_object_add(fish_obj, "health", json_object_new_double(fish->health));
            json_object_object_add(fish_obj, "hunger", json_object_new_double(fish->hunger));
            json_object_object_add(fish_obj, "energy", json_object_new_double(fish->energy));
            json_object_object_add(fish_obj, "age", json_object_new_double(fish->age));
            json_object_object_add(fish_obj, "image_facing", json_object_new_int(fish->image_facing));
            json_object_object_add(fish_obj, "image_path", fish->image_path ? json_object_new_string(fish->image_path) : NULL);
            json_object_object_add(fish_obj, "group_id", json_object_new_int(fish->group ? fish->group->id : -1));
            json_object_object_add(fish_obj, "is_leader", json_object_new_boolean(fish->is_leader));

            json_object_array_add(fish_array, fish_obj);
        }
        fish = fish->next;
    }
    json_object_object_add(root, "fish", fish_array);

    // Save groups
    Group *group = g_aquarium->group_list;
    while (group)
    {
        struct json_object *group_obj = json_object_new_object();

        json_object_object_add(group_obj, "id", json_object_new_int(group->id));
        json_object_object_add(group_obj, "name", json_object_new_string(group->name));
        json_object_object_add(group_obj, "leader_id", json_object_new_int(group->leader->id));
        json_object_object_add(group_obj, "member_count", json_object_new_int(group->member_count));

        // Save member IDs in order
        struct json_object *members_array = json_object_new_array();
        Fish *member = group->members_head;
        while (member)
        {
            json_object_array_add(members_array, json_object_new_int(member->id));
            member = member->next;
        }
        json_object_object_add(group_obj, "members", members_array);

        json_object_array_add(groups_array, group_obj);
        group = group->next;
    }
    json_object_object_add(root, "groups", groups_array);

    // Write to file
    const char *json_string = json_object_to_json_string_ext(root, JSON_C_TO_STRING_PRETTY);
    FILE *file = fopen(filename, "w");
    if (file)
    {
        fprintf(file, "%s", json_string);
        fclose(file);
        char msg[256];
        snprintf(msg, sizeof(msg), "✅ Session saved to: %s", filename);
        show_message(msg);
    }
    else
    {
        show_message("❌ Error saving session!");
    }

    json_object_put(root);
}

// Load aquarium state from JSON file
void load_aquarium_session(const char *filename)
{
    FILE *file = fopen(filename, "r");
    if (!file)
    {
        show_message("❌ Could not open file!");
        return;
    }

    // Read file content
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);
    char *json_string = malloc(file_size + 1);
    fread(json_string, 1, file_size, file);
    json_string[file_size] = '\0';
    fclose(file);

    // Parse JSON
    struct json_object *root = json_tokener_parse(json_string);
    free(json_string);

    if (!root)
    {
        show_message("❌ Error parsing session file!");
        return;
    }

    // Clear current simulation first
    on_clear_simulation(NULL, NULL);

    // Load metadata
    struct json_object *temp;
    json_object_object_get_ex(root, "total_fish_created", &temp);
    g_aquarium->total_fish_created = json_object_get_int(temp);
    json_object_object_get_ex(root, "total_fish_dead", &temp);
    g_aquarium->total_fish_dead = json_object_get_int(temp);
    json_object_object_get_ex(root, "total_eats", &temp);
    g_aquarium->total_eats = json_object_get_int(temp);
    json_object_object_get_ex(root, "next_fish_id", &temp);
    g_aquarium->next_fish_id = json_object_get_int(temp);
    json_object_object_get_ex(root, "next_group_id", &temp);
    g_aquarium->next_group_id = json_object_get_int(temp);
    json_object_object_get_ex(root, "paused", &temp);
    g_aquarium->paused = json_object_get_boolean(temp);

    // First pass: Create all fish without group associations
    struct json_object *fish_array;
    json_object_object_get_ex(root, "fish", &fish_array);
    int fish_count = json_object_array_length(fish_array);

    Fish **loaded_fish = malloc(sizeof(Fish *) * fish_count);

    for (int i = 0; i < fish_count; i++)
    {
        struct json_object *fish_obj = json_object_array_get_idx(fish_array, i);

        const char *species = json_object_get_string(json_object_object_get(fish_obj, "species"));
        double x = json_object_get_double(json_object_object_get(fish_obj, "x"));
        double y = json_object_get_double(json_object_object_get(fish_obj, "y"));
        double size = json_object_get_double(json_object_object_get(fish_obj, "size"));
        double speed = json_object_get_double(json_object_object_get(fish_obj, "speed"));
        int type = json_object_get_int(json_object_object_get(fish_obj, "type"));
        int diet = json_object_get_int(json_object_object_get(fish_obj, "diet"));
        int gender = json_object_get_int(json_object_object_get(fish_obj, "gender"));
        int facing = json_object_get_int(json_object_object_get(fish_obj, "image_facing"));
        const char *image_path = json_object_get_string(json_object_object_get(fish_obj, "image_path"));

        Fish *fish = create_fish(species, image_path, x, y, size, speed, type, diet, gender, facing);
        fish->id = json_object_get_int(json_object_object_get(fish_obj, "id"));
        fish->vx = json_object_get_double(json_object_object_get(fish_obj, "vx"));
        fish->vy = json_object_get_double(json_object_object_get(fish_obj, "vy"));
        fish->health = json_object_get_double(json_object_object_get(fish_obj, "health"));
        fish->hunger = json_object_get_double(json_object_object_get(fish_obj, "hunger"));
        fish->energy = json_object_get_double(json_object_object_get(fish_obj, "energy"));
        fish->age = json_object_get_double(json_object_object_get(fish_obj, "age"));

        // Don't add to groups yet
        fish->group = NULL;
        fish->is_leader = 0;

        // Add to list directly
        fish->next = g_aquarium->fish_list;
        if (g_aquarium->fish_list)
            g_aquarium->fish_list->prev = fish;
        g_aquarium->fish_list = fish;

        loaded_fish[i] = fish;
    }

    // Second pass: Load groups and assign fish to groups
    struct json_object *groups_array;
    json_object_object_get_ex(root, "groups", &groups_array);
    int group_count = json_object_array_length(groups_array);

    for (int i = 0; i < group_count; i++)
    {
        struct json_object *group_obj = json_object_array_get_idx(groups_array, i);

        int group_id = json_object_get_int(json_object_object_get(group_obj, "id"));
        const char *group_name = json_object_get_string(json_object_object_get(group_obj, "name"));
        int leader_id = json_object_get_int(json_object_object_get(group_obj, "leader_id"));

        // Find leader fish
        Fish *leader = NULL;
        for (int j = 0; j < fish_count; j++)
        {
            if (loaded_fish[j]->id == leader_id)
            {
                leader = loaded_fish[j];
                break;
            }
        }

        if (leader)
        {
            Group *group = create_group(group_name, leader);
            group->id = group_id; // Preserve original ID

            // Add members
            struct json_object *members_array;
            json_object_object_get_ex(group_obj, "members", &members_array);
            int member_count = json_object_array_length(members_array);

            // Skip first member (leader already added)
            for (int m = 1; m < member_count; m++)
            {
                int member_id = json_object_get_int(json_object_array_get_idx(members_array, m));
                for (int j = 0; j < fish_count; j++)
                {
                    if (loaded_fish[j]->id == member_id && loaded_fish[j] != leader)
                    {
                        add_fish_to_group(group, loaded_fish[j]);
                        break;
                    }
                }
            }
        }
    }

    free(loaded_fish);
    json_object_put(root);

    update_ui_info();
    gtk_widget_queue_draw(g_aquarium->drawing_area);

    char msg[256];
    snprintf(msg, sizeof(msg), "✅ Loaded %d fish and %d groups", fish_count, group_count);
    show_message(msg);
}

// Show save dialog
void show_save_dialog(void)
{
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Save Aquarium Session",
                                                    NULL, GTK_FILE_CHOOSER_ACTION_SAVE,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_Save", GTK_RESPONSE_ACCEPT, NULL);

    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dialog), "aquarium_session.json");

    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "JSON Files");
    gtk_file_filter_add_pattern(filter, "*.json");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
    {
        char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        save_aquarium_session(filename);
        g_free(filename);
    }

    gtk_widget_destroy(dialog);
}

// Show load dialog
void show_load_dialog(void)
{
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Load Aquarium Session",
                                                    NULL, GTK_FILE_CHOOSER_ACTION_OPEN,
                                                    "_Cancel", GTK_RESPONSE_CANCEL,
                                                    "_Load", GTK_RESPONSE_ACCEPT, NULL);

    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "JSON Files");
    gtk_file_filter_add_pattern(filter, "*.json");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
    {
        char *filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));

        // Ask user about new/load
        GtkWidget *confirm = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL,
                                                    GTK_MESSAGE_QUESTION, GTK_BUTTONS_YES_NO,
                                                    "Load session? Current aquarium will be replaced.");

        if (gtk_dialog_run(GTK_DIALOG(confirm)) == GTK_RESPONSE_YES)
        {
            load_aquarium_session(filename);
        }
        gtk_widget_destroy(confirm);
        g_free(filename);
    }

    gtk_widget_destroy(dialog);
}

// Show startup dialog (New or Load)
void show_startup_dialog(void)
{
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Aquarium Simulator",
                                                    NULL, GTK_DIALOG_MODAL,
                                                    "_New Session", GTK_RESPONSE_NO,
                                                    "_Load Session", GTK_RESPONSE_YES,
                                                    NULL);

    gtk_window_set_default_size(GTK_WINDOW(dialog), 400, 200);
    gtk_window_set_position(GTK_WINDOW(dialog), GTK_WIN_POS_CENTER);

    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 20);

    GtkWidget *title = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(title),
                         "<span size='x-large' weight='bold'>🐠 Aquarium Simulator</span>");
    gtk_box_pack_start(GTK_BOX(vbox), title, FALSE, FALSE, 0);

    GtkWidget *subtitle = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(subtitle),
                         "<span size='medium'>Choose how to start your aquarium</span>");
    gtk_box_pack_start(GTK_BOX(vbox), subtitle, FALSE, FALSE, 0);

    gtk_container_add(GTK_CONTAINER(content), vbox);
    gtk_widget_show_all(dialog);

    int response = gtk_dialog_run(GTK_DIALOG(dialog));

    if (response == GTK_RESPONSE_YES)
    {
        // Load session
        gtk_widget_destroy(dialog);
        show_load_dialog();
    }
    else
    {
        // New session - empty aquarium
        gtk_widget_destroy(dialog);
    }
}

// UI Callbacks for save/load
void on_save_session_clicked(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    show_save_dialog();
}

void on_load_session_clicked(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    show_load_dialog();
}

void on_new_session_clicked(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;

    GtkWidget *confirm = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL,
                                                GTK_MESSAGE_QUESTION, GTK_BUTTONS_YES_NO,
                                                "Start new session? Current aquarium will be cleared.");

    if (gtk_dialog_run(GTK_DIALOG(confirm)) == GTK_RESPONSE_YES)
    {
        on_clear_simulation(NULL, NULL);
        show_message("✅ Started new session!");
    }
    gtk_widget_destroy(confirm);
}