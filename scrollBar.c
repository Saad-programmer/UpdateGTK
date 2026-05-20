#include"structures.h"

int main() {
    ProgramStart();
    
    box *main_box = create_vbox(5, FALSE);
    
    // Add just a few items
    for (int i = 1; i <= 50; i++) {
        char label_text[50];
        snprintf(label_text, sizeof(label_text), "Item %d", i);
        label *lb = create_label();
        lb->text = g_strdup(label_text);
        update_label(lb);
        add_to_box(main_box, lb->label);
    }
    
    scrollbar *scr = create_scrollbar();
    scr->width = 400;
    scr->height = 300;
    scr->v_visible = TRUE;   
    scr->h_visible = FALSE;   
    scr->bg_color = "#e0e0e0";
    update_scrollbar(scr);
    
    set_scrollbar_child(scr, main_box->box);
    
    window *win = create_window();
    win->title = "Forced Scrollbars Example";
    win->width = 500;
    win->height = 400;
    update_window(win);
    add_to_window(win, scr->scrolled_window);
    display_window(win);
    
    MainStart();
    ProgramEnd();
    
    return 0;
}