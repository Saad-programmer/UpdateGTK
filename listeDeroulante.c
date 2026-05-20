#include "structures.h"

int main() {
    ProgramStart();
    
    // Create window
    window *win = create_window();
    win->title = "Simple Selector";
    win->width = 300;
    win->height = 200;
    update_window(win);
    
    // Create box
    box *main_box = create_vbox(20, FALSE);
    main_box->margin_top = 30;
    main_box->margin_left = 30;
    update_box(main_box);
    
    // Create selector
    selector *myselect = create_selector();
    
    // Add options
    add_option(myselect, "Option 1");
    add_option(myselect, "Option 2");
    add_option(myselect, "Option 3");
    add_option(myselect, "Option 4");
    
    // Select second option
    select_by_index(myselect, 0);
    
    // Set size
    myselect->width = 200;
    update_selector(myselect);
    
    // Add to window
    add_to_box(main_box, myselect->combo_box);
    add_to_window(win, main_box->box);
    display_window(win);
    
    MainStart();
    ProgramEnd();
    
    return 0;
}