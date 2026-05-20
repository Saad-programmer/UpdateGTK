#include "structures.h"
#include <glib.h>

// Callback functions
void on_button_click(GtkWidget *widget, gpointer data) {
    g_print("Button clicked: %s\n", (char*)data);
}

void on_entry_changed(GtkWidget *widget, gpointer data) {
    const char *text = gtk_entry_get_text(GTK_ENTRY(widget));
    g_print("Entry changed: %s\n", text);
}

void on_check_toggled(GtkWidget *widget, gpointer data) {
    gboolean active = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(widget));
    g_print("Check button toggled: %s\n", active ? "ON" : "OFF");
}

void on_radio_toggled(GtkWidget *widget, gpointer data) {
    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(widget))) {
        g_print("Radio selected: %s\n", (char*)data);
    }
}

void on_menu_item_clicked(GtkWidget *widget, gpointer data) {
    g_print("Menu item clicked: %s\n", (char*)data);
}

int main(int argc, char *argv[]) {
    ProgramStart();

    // Create window
    window *window_0 = create_window();
    window_0->title = "My Test App";
    window_0->width = 600;
    window_0->height = 400;
    window_0->bg_color = "#f0f0f0";
    update_window(window_0);

    // Create vertical box
    box *vbox_1 = create_vbox(10, FALSE);
    vbox_1->margin_top = 20;
    vbox_1->margin_bottom = 20;
    vbox_1->margin_left = 20;
    vbox_1->margin_right = 20;
    update_box(vbox_1);

    // Create label
    label *label_2 = create_label();
    label_2->text = "Welcome to GTK Parser!";
    label_2->color = "#2c3e50";
    label_2->font_family = "Arial";
    label_2->style = "bold";
    label_2->position = "center";
    update_label(label_2);

    // Create label
    label *label_3 = create_label();
    label_3->text = "This is a test interface";
    label_3->color = "#34495e";
    label_3->position = "center";
    update_label(label_3);

    // Create horizontal box
    box *hbox_4 = create_hbox(10, FALSE);
    update_box(hbox_4);

    // Create button
    button *button_5 = create_button();
    button_5->label = "Button 1";
    button_5->bg_color = "#4CAF50";
    button_5->width = 100;
    button_5->height = 35;
    button_5->click_callback = on_button_click;
    button_5->callback_data = button_5->label;
    update_button(button_5);

    // Create button
    button *button_6 = create_button();
    button_6->label = "Button 2";
    button_6->bg_color = "#2196F3";
    button_6->width = 100;
    button_6->height = 35;
    button_6->click_callback = on_button_click;
    button_6->callback_data = button_6->label;
    update_button(button_6);

    // Create entry
    entry *entry_7 = create_entry();
    entry_7->placeholder_text = "Enter your name...";
    entry_7->width = 300;
    entry_7->visibility = FALSE;
    entry_7->changed_callback = on_entry_changed;
    update_entry(entry_7);

    // Create checkbox
    check_button *checkbox_8 = create_check_button();
    checkbox_8->active = TRUE;
    checkbox_8->toggled_callback = on_check_toggled;
    update_check_button(checkbox_8);

    // Create radio button
    radio_button *radiobutton_9 = create_radio_button("colors", "Option");
    radiobutton_9->active = TRUE;
    radiobutton_9->toggled_callback = on_radio_toggled;
    radiobutton_9->callback_data = radiobutton_9->label;
    update_radio_button(radiobutton_9);

    // Create radio button
    radio_button *radiobutton_10 = create_radio_button("colors", "Option");
    radiobutton_10->toggled_callback = on_radio_toggled;
    radiobutton_10->callback_data = radiobutton_10->label;
    update_radio_button(radiobutton_10);

    // Create radio button
    radio_button *radiobutton_11 = create_radio_button("colors", "Blue");
    radiobutton_11->toggled_callback = on_radio_toggled;
    radiobutton_11->callback_data = radiobutton_11->label;
    update_radio_button(radiobutton_11);

    // Create label
    label *label_12 = create_label();
    label_12->text = "Groupe 2";
    label_12->color = "#2c3e50";
    label_12->font_family = "Arial";
    label_12->style = "italic";
    label_12->position = "center";
    update_label(label_12);

    // Create radio button
    radio_button *radiobutton_13 = create_radio_button("test", "Option");
    radiobutton_13->active = TRUE;
    radiobutton_13->toggled_callback = on_radio_toggled;
    radiobutton_13->callback_data = radiobutton_13->label;
    update_radio_button(radiobutton_13);

    // Create radio button
    radio_button *radiobutton_14 = create_radio_button("test", "Option");
    radiobutton_14->toggled_callback = on_radio_toggled;
    radiobutton_14->callback_data = radiobutton_14->label;
    update_radio_button(radiobutton_14);

    // Create radio button
    radio_button *radiobutton_15 = create_radio_button("test", "Blue");
    radiobutton_15->toggled_callback = on_radio_toggled;
    radiobutton_15->callback_data = radiobutton_15->label;
    update_radio_button(radiobutton_15);

    // Create label
    label *label_16 = create_label();
    label_16->text = "Groupe 2";
    label_16->color = "#2c3e50";
    label_16->font_family = "Arial";
    label_16->style = "italic";
    label_16->position = "center";
    update_label(label_16);

    // Create radio button
    radio_button *radiobutton_17 = create_radio_button("Groupement", "Test");
    radiobutton_17->active = TRUE;
    radiobutton_17->toggled_callback = on_radio_toggled;
    radiobutton_17->callback_data = radiobutton_17->label;
    update_radio_button(radiobutton_17);

    // Create radio button
    radio_button *radiobutton_18 = create_radio_button("Groupement", "Green");
    radiobutton_18->toggled_callback = on_radio_toggled;
    radiobutton_18->callback_data = radiobutton_18->label;
    update_radio_button(radiobutton_18);

    // Create radio button
    radio_button *radiobutton_19 = create_radio_button("Groupement", "Blue");
    radiobutton_19->toggled_callback = on_radio_toggled;
    radiobutton_19->callback_data = radiobutton_19->label;
    update_radio_button(radiobutton_19);

    // Create label
    label *label_20 = create_label();
    label_20->text = "Check 3";
    label_20->color = "#2c3e50";
    label_20->font_family = "Arial";
    label_20->style = "italic";
    label_20->position = "center";
    update_label(label_20);

    // Create checkbox
    check_button *checkbox_21 = create_check_button();
    checkbox_21->active = TRUE;
    checkbox_21->label = "Test";
    checkbox_21->toggled_callback = on_check_toggled;
    update_check_button(checkbox_21);

    // Create checkbox
    check_button *checkbox_22 = create_check_button();
    checkbox_22->label = "TEST3";
    checkbox_22->toggled_callback = on_check_toggled;
    update_check_button(checkbox_22);

    // Create checkbox
    check_button *checkbox_23 = create_check_button();
    checkbox_23->label = "TEST3";
    checkbox_23->toggled_callback = on_check_toggled;
    update_check_button(checkbox_23);


    // Add widgets to containers

    // Add menu items to menus

    // Add other widgets to containers
    ADD_TO_WINDOW(window_0, get_box_widget(vbox_1));
    add_to_box(vbox_1, label_2->label);
    add_to_box(vbox_1, label_3->label);
    add_to_box(vbox_1, get_box_widget(hbox_4));
    add_to_box(hbox_4, button_5->button);
    add_to_box(hbox_4, button_6->button);
    add_to_box(vbox_1, entry_7->entry);
    add_to_box(vbox_1, checkbox_8->checkbutton);
    add_to_box(vbox_1, radiobutton_9->radio_button);
    add_to_box(vbox_1, radiobutton_10->radio_button);
    add_to_box(vbox_1, radiobutton_11->radio_button);
    add_to_box(vbox_1, label_12->label);
    add_to_box(vbox_1, radiobutton_13->radio_button);
    add_to_box(vbox_1, radiobutton_14->radio_button);
    add_to_box(vbox_1, radiobutton_15->radio_button);
    add_to_box(vbox_1, label_16->label);
    add_to_box(vbox_1, radiobutton_17->radio_button);
    add_to_box(vbox_1, radiobutton_18->radio_button);
    add_to_box(vbox_1, radiobutton_19->radio_button);
    add_to_box(vbox_1, label_20->label);
    add_to_box(vbox_1, checkbox_21->checkbutton);
    add_to_box(vbox_1, checkbox_22->checkbutton);
    add_to_box(vbox_1, checkbox_23->checkbutton);

    // Display window and start main loop
    gtk_widget_show_all(window_0->win);
    g_signal_connect(window_0->win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    MainStart();
    ProgramEnd();

    return 0;
}
