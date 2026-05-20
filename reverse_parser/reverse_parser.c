#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_LINE    4096
#define MAX_WIDGETS 200
#define MAX_ATTRS   50

// ─── Data structures ────────────────────────────────────────────────────────

typedef struct {
    char key[64];
    char value[512];
} Attr;

typedef struct {
    char var_name[64];   // e.g. "btn_3"
    char htm_tag[64];    // e.g. "button"
    char parent[64];     // var name of parent container, or "none"
    Attr attrs[MAX_ATTRS];
    int  attr_count;
    int  is_container;
} HtmWidget;

static HtmWidget widgets[MAX_WIDGETS];
static int       widget_count = 0;

// ─── Helpers ────────────────────────────────────────────────────────────────

static char *trim(char *s) {
    if (!s) return "";
    while (isspace((unsigned char)*s)) s++;
    if (!*s) return s;
    char *e = s + strlen(s) - 1;
    while (e > s && isspace((unsigned char)*e)) e--;
    e[1] = '\0';
    return s;
}

// Return pointer to widget with given var_name, or NULL
static HtmWidget *find_widget(const char *var) {
    for (int i = 0; i < widget_count; i++)
        if (strcmp(widgets[i].var_name, var) == 0)
            return &widgets[i];
    return NULL;
}

// Add or update an attribute on a widget
static void set_attr(HtmWidget *w, const char *key, const char *val) {
    for (int i = 0; i < w->attr_count; i++) {
        if (strcmp(w->attrs[i].key, key) == 0) {
            strncpy(w->attrs[i].value, val, 511);
            return;
        }
    }
    if (w->attr_count >= MAX_ATTRS) return;
    strncpy(w->attrs[w->attr_count].key,   key, 63);
    strncpy(w->attrs[w->attr_count].value, val, 511);
    w->attr_count++;
}

// Extract the first unquoted token after needle in line (writes into out)
static int extract_string_arg(const char *line, const char *needle, char *out, int out_size) {
    const char *p = strstr(line, needle);
    if (!p) return 0;
    p += strlen(needle);
    while (*p == ' ' || *p == '(') p++;
    // skip optional cast
    if (*p == '(') { while (*p && *p != ')') p++; if (*p) p++; }
    while (*p == ' ') p++;
    char delim = 0;
    if (*p == '"' || *p == '\'') { delim = *p++; }
    int i = 0;
    while (*p && i < out_size - 1) {
        if (delim && *p == delim) break;
        if (!delim && (*p == ',' || *p == ')' || *p == ';' || isspace((unsigned char)*p))) break;
        out[i++] = *p++;
    }
    out[i] = '\0';
    return i > 0;
}

// ─── Line-by-line C parser ───────────────────────────────────────────────────

/*
 * We scan for patterns like:
 *   window  *foo  = create_window();
 *   box     *foo  = create_vbox(...);
 *   foo->title    = "...";
 *   add_to_box(parent, foo->label);
 *   ADD_TO_WINDOW(win, foo->header_bar);
 *   create_radio_button("group","label")
 *   add_menu_item(menu_var, "Label", ...)
 *   add_menu_separator(menu_var)
 *
 * We build a flat list of HtmWidget, then emit them indented.
 */

// Map C type / create_xxx call → htm tag
static const char *c_type_to_tag(const char *create_call) {
    if (strstr(create_call, "create_window"))         return "window";
    if (strstr(create_call, "create_header_bar"))      return "headerbar";
    if (strstr(create_call, "create_vbox"))            return "vbox";
    if (strstr(create_call, "create_hbox"))            return "hbox";
    if (strstr(create_call, "create_button"))          return "button";
    if (strstr(create_call, "create_label"))           return "label";
    if (strstr(create_call, "create_entry"))           return "entry";
    if (strstr(create_call, "create_check_button"))    return "checkbox";
    if (strstr(create_call, "create_radio_button"))    return "radiobutton";
    if (strstr(create_call, "create_progress_bar"))    return "progressbar";
    if (strstr(create_call, "create_spinner"))         return "spinner";
    if (strstr(create_call, "create_image"))           return "image";
    if (strstr(create_call, "create_horizontal_menu")) return "menu";
    if (strstr(create_call, "create_vertical_menu"))   return "menu";
    if (strstr(create_call, "create_submenu"))         return "menu";
    if (strstr(create_call, "create_menu_button"))     return "menu_button";
    return NULL;
}

static int is_container_tag(const char *tag) {
    return (strcmp(tag, "window") == 0 ||
            strcmp(tag, "headerbar") == 0 ||
            strcmp(tag, "vbox") == 0 ||
            strcmp(tag, "hbox") == 0 ||
            strcmp(tag, "menu") == 0 ||
            strcmp(tag, "menu_button") == 0);
}

// Extract var name from   type *VAR = ...
// Returns 1 on success
static int extract_var_name(const char *line, char *var, int var_size) {
    const char *star = strchr(line, '*');
    if (!star) return 0;
    star++;
    while (isspace((unsigned char)*star)) star++;
    int i = 0;
    while (*star && (isalnum((unsigned char)*star) || *star == '_') && i < var_size - 1)
        var[i++] = *star++;
    var[i] = '\0';
    return i > 0;
}

// Extract assignment:  var->field = "value";  or  var->field = VALUE;
// Returns 1 if found
static int extract_assignment(const char *line, char *var, char *field, char *value) {
    const char *arrow = strstr(line, "->");
    if (!arrow) return 0;

    // var name before ->
    const char *start = line;
    while (isspace((unsigned char)*start)) start++;
    int i = 0;
    while (start < arrow && (isalnum((unsigned char)*start) || *start == '_') && i < 63)
        var[i++] = *start++;
    var[i] = '\0';

    // field name after ->
    arrow += 2;
    i = 0;
    while (*arrow && (isalnum((unsigned char)*arrow) || *arrow == '_') && i < 63)
        field[i++] = *arrow++;
    field[i] = '\0';

    // value after =
    const char *eq = strchr(arrow, '=');
    if (!eq) return 0;
    eq++;
    while (isspace((unsigned char)*eq)) eq++;

    // strip quotes or grab token
    if (*eq == '"') {
        eq++;
        i = 0;
        while (*eq && *eq != '"' && i < 511)
            value[i++] = *eq++;
        value[i] = '\0';
    } else {
        i = 0;
        while (*eq && *eq != ';' && !isspace((unsigned char)*eq) && i < 511)
            value[i++] = *eq++;
        value[i] = '\0';
    }
    return 1;
}

// Parse add_to_box(parent_var, child_expr) → sets child->parent = parent_var
// child_expr may be: child->label, child->button, get_box_widget(child), get_spinner_widget(child)
static void parse_add_to_box(const char *line) {
    const char *p = strstr(line, "add_to_box");
    if (!p) p = strstr(line, "add_to_box_with_properties");
    if (!p) return;

    p = strchr(p, '(');
    if (!p) return;
    p++;

    // parent var
    char parent[64] = {0};
    int i = 0;
    while (*p && *p != ',' && (isalnum((unsigned char)*p) || *p == '_') && i < 63)
        parent[i++] = *p++;
    parent[i] = '\0';

    // skip comma
    while (*p && *p != ',') p++;
    if (*p) p++;
    while (isspace((unsigned char)*p)) p++;

    // child expression: could be "foo->label", "get_box_widget(foo)", etc.
    char child_var[64] = {0};

    if (strncmp(p, "get_box_widget(", 15) == 0 ||
        strncmp(p, "get_spinner_widget(", 19) == 0) {
        const char *lp = strchr(p, '(');
        if (lp) {
            lp++;
            i = 0;
            while (*lp && *lp != ')' && (isalnum((unsigned char)*lp) || *lp == '_') && i < 63)
                child_var[i++] = *lp++;
            child_var[i] = '\0';
        }
    } else {
        // foo->field  or  just foo
        i = 0;
        while (*p && (isalnum((unsigned char)*p) || *p == '_') && i < 63)
            child_var[i++] = *p++;
        child_var[i] = '\0';
    }

    if (!child_var[0] || !parent[0]) return;

    HtmWidget *child = find_widget(child_var);
    if (child && strcmp(child->parent, "none") == 0)
        strncpy(child->parent, parent, 63);
}

// Parse ADD_TO_WINDOW(win, foo->header_bar) or ADD_TO_WINDOW(win, get_box_widget(foo))
static void parse_add_to_window(const char *line) {
    const char *p = strstr(line, "ADD_TO_WINDOW");
    if (!p) p = strstr(line, "add_to_window");
    if (!p) return;

    p = strchr(p, '(');
    if (!p) return;
    p++;

    char parent[64] = {0};
    int i = 0;
    while (*p && *p != ',' && (isalnum((unsigned char)*p) || *p == '_') && i < 63)
        parent[i++] = *p++;
    parent[i] = '\0';

    while (*p && *p != ',') p++;
    if (*p) p++;
    while (isspace((unsigned char)*p)) p++;

    char child_var[64] = {0};
    if (strncmp(p, "get_box_widget(", 15) == 0) {
        const char *lp = strchr(p, '(');
        if (lp) { lp++; i = 0; while (*lp && *lp != ')' && i < 63) child_var[i++] = *lp++; child_var[i]='\0'; }
    } else {
        i = 0;
        while (*p && (isalnum((unsigned char)*p) || *p == '_') && i < 63)
            child_var[i++] = *p++;
        child_var[i] = '\0';
    }

    if (!child_var[0]) return;
    HtmWidget *child = find_widget(child_var);
    if (child && strcmp(child->parent, "none") == 0)
        strncpy(child->parent, parent, 63);
}

// Parse set_menu_button_menu(btn_var, menu_var) → menu->parent = btn_var
static void parse_set_menu_button_menu(const char *line) {
    const char *p = strstr(line, "set_menu_button_menu");
    if (!p) return;
    p = strchr(p, '(');
    if (!p) return;
    p++;

    char btn[64]={0}, men[64]={0};
    int i=0;
    while (*p && *p != ',' && (isalnum((unsigned char)*p)||*p=='_') && i<63) btn[i++]=*p++;
    btn[i]='\0';
    while (*p && *p!=',') p++;
    if (*p) p++;
    while (isspace((unsigned char)*p)) p++;
    i=0;
    while (*p && *p!=',' && *p!=')' && (isalnum((unsigned char)*p)||*p=='_') && i<63) men[i++]=*p++;
    men[i]='\0';

    HtmWidget *mw = find_widget(men);
    if (mw) strncpy(mw->parent, btn, 63);
}

// Parse add_menu_item(menu_var, "Label", ...) → create a pseudo widget
static void parse_add_menu_item(const char *line) {
    int is_check = (strstr(line, "add_check_menu_item") != NULL);
    const char *fn = is_check ? "add_check_menu_item" : "add_menu_item";
    const char *p = strstr(line, fn);
    if (!p) return;
    p = strchr(p, '(');
    if (!p) return;
    p++;

    char menu_var[64]={0};
    int i=0;
    while (*p && *p!=',' && (isalnum((unsigned char)*p)||*p=='_') && i<63) menu_var[i++]=*p++;
    menu_var[i]='\0';
    while (*p && *p!=',') p++;
    if (*p) p++;
    while (isspace((unsigned char)*p)) p++;

    char label[512]={0};
    if (*p=='"') {
        p++;
        i=0;
        while (*p && *p!='"' && i<511) label[i++]=*p++;
        label[i]='\0';
    }
    if (!label[0]) return;

    if (widget_count >= MAX_WIDGETS) return;
    HtmWidget *w = &widgets[widget_count++];
    strncpy(w->htm_tag,  "menu_item", 63);
    snprintf(w->var_name, 64, "_item_%d", widget_count);
    strncpy(w->parent, menu_var, 63);
    w->is_container = 0;
    w->attr_count = 0;
    set_attr(w, "label", label);
    if (is_check) set_attr(w, "check", "true");
}

// Parse add_menu_separator(menu_var)
static void parse_add_menu_separator(const char *line) {
    const char *p = strstr(line, "add_menu_separator");
    if (!p) return;
    p = strchr(p, '(');
    if (!p) return;
    p++;

    char menu_var[64]={0};
    int i=0;
    while (*p && *p!=')' && (isalnum((unsigned char)*p)||*p=='_') && i<63) menu_var[i++]=*p++;
    menu_var[i]='\0';
    if (!menu_var[0]) return;

    if (widget_count >= MAX_WIDGETS) return;
    HtmWidget *w = &widgets[widget_count++];
    strncpy(w->htm_tag,  "menu_separator", 63);
    snprintf(w->var_name, 64, "_sep_%d", widget_count);
    strncpy(w->parent, menu_var, 63);
    w->is_container = 0;
    w->attr_count = 0;
}

static void parse_line(const char *raw) {
    char line[MAX_LINE];
    strncpy(line, raw, MAX_LINE - 1);
    line[MAX_LINE-1] = '\0';
    char *t = trim(line);

    // Skip comments, empty lines, preprocessor
    if (!t[0] || t[0]=='/' || t[0]=='#') return;

    // ── Widget creation ──────────────────────────────────────────────────────
    if (strstr(t, "= create_")) {
        char var[64]={0};
        if (!extract_var_name(t, var, 64)) return;
        const char *tag = c_type_to_tag(t);
        if (!tag) return;

        if (widget_count >= MAX_WIDGETS) return;
        HtmWidget *w = &widgets[widget_count++];
        strncpy(w->var_name,  var, 63);
        strncpy(w->htm_tag,   tag, 63);
        strncpy(w->parent,    "none", 63);
        w->is_container = is_container_tag(tag);
        w->attr_count   = 0;

        // Inline args for create_vbox / create_hbox: create_vbox(spacing, homogeneous)
        if (strcmp(tag, "vbox") == 0 || strcmp(tag, "hbox") == 0) {
            const char *lp = strchr(t, '(');
            if (lp) {
                lp++;
                char spacing[32]={0};
                int i=0;
                while (*lp && *lp!=',' && i<31) spacing[i++]=*lp++;
                spacing[i]='\0';
                if (lp && *lp==',') {
                    lp++;
                    char hom[32]={0};
                    i=0;
                    while (*lp && *lp!=')' && i<31) hom[i++]=*lp++;
                    hom[i]='\0';
                    trim(hom);
                    if (strcmp(trim(spacing),"0")!=0) set_attr(w,"spacing",trim(spacing));
                    if (strcmp(trim(hom),"FALSE")!=0 && strcmp(trim(hom),"0")!=0)
                        set_attr(w,"homogeneous","true");
                }
            }
        }

        // create_menu_button("label") or create_menu_button_with_icon("icon")
        if (strcmp(tag, "menu_button") == 0) {
            char buf[512]={0};
            if (strstr(t,"create_menu_button_with_icon")) {
                if (extract_string_arg(t, "create_menu_button_with_icon", buf, 512))
                    set_attr(w, "icon", buf);
            } else {
                if (extract_string_arg(t, "create_menu_button(", buf, 512))
                    set_attr(w, "label", buf);
            }
        }

        // create_radio_button("group","label")
        if (strcmp(tag, "radiobutton") == 0) {
            const char *lp = strchr(t, '(');
            if (lp) {
                lp++;
                char grp[64]={0}, lbl[256]={0};
                if (*lp=='"') {
                    lp++;
                    int i=0; while (*lp && *lp!='"' && i<63) grp[i++]=*lp++; grp[i]='\0';
                    if (*lp=='"') lp++;
                }
                while (*lp && *lp!='"') lp++;
                if (*lp=='"') {
                    lp++;
                    int i=0; while (*lp && *lp!='"' && i<255) lbl[i++]=*lp++; lbl[i]='\0';
                }
                if (grp[0]) set_attr(w,"group",grp);
                if (lbl[0]) set_attr(w,"label",lbl);
            }
        }

        // create_horizontal_menu → orientation=horizontal
        if (strstr(t,"create_horizontal_menu"))
            set_attr(w,"orientation","horizontal");

        return;
    }

    // ── Property assignment:  var->field = value ─────────────────────────────
    if (strstr(t, "->") && strchr(t,'=') && !strstr(t,"==")) {
        char var[64]={0}, field[64]={0}, value[512]={0};
        if (!extract_assignment(t, var, field, value)) return;
        HtmWidget *w = find_widget(var);
        if (!w) return;

        // Map C field names → htm attribute names
        if      (strcmp(field,"title")==0)            set_attr(w,"title",value);
        else if (strcmp(field,"sub_title")==0)        set_attr(w,"subtitle",value);
        else if (strcmp(field,"title_style")==0)      set_attr(w,"titlestyle",value);
        else if (strcmp(field,"width")==0)            set_attr(w,"width",value);
        else if (strcmp(field,"height")==0)           set_attr(w,"height",value);
        else if (strcmp(field,"bg_color")==0)         set_attr(w,"bgcolor",value);
        else if (strcmp(field,"resizable")==0)        set_attr(w,"resizable", strcmp(value,"TRUE")==0?"true":"false");
        else if (strcmp(field,"modal")==0)            set_attr(w,"modal", strcmp(value,"TRUE")==0?"true":"false");
        else if (strcmp(field,"opacity")==0)          set_attr(w,"opacity",value);
        else if (strcmp(field,"fullscreen")==0)       set_attr(w,"fullscreen", strcmp(value,"TRUE")==0?"true":"false");
        else if (strcmp(field,"close_button_show")==0) set_attr(w,"showclose", strcmp(value,"TRUE")==0?"true":"false");
        else if (strcmp(field,"label")==0)            set_attr(w,"label",value);
        else if (strcmp(field,"text")==0)             set_attr(w,"text",value);
        else if (strcmp(field,"color")==0)            set_attr(w,"color",value);
        else if (strcmp(field,"font_family")==0)      set_attr(w,"font",value);
        else if (strcmp(field,"style")==0)            set_attr(w,"style",value);
        else if (strcmp(field,"position")==0)         set_attr(w,"position",value);
        else if (strcmp(field,"placeholder_text")==0) set_attr(w,"placeholder",value);
        else if (strcmp(field,"visibility")==0)       set_attr(w,"visibility",value);
        else if (strcmp(field,"active")==0)           set_attr(w,"active", strcmp(value,"TRUE")==0?"true":"false");
        else if (strcmp(field,"file_name")==0)        set_attr(w,"file",value);
        else if (strcmp(field,"pixel_size")==0)       set_attr(w,"pixelsize",value);
        else if (strcmp(field,"fraction")==0)         set_attr(w,"fraction",value);
        else if (strcmp(field,"show_text")==0)        set_attr(w,"showtext", strcmp(value,"TRUE")==0?"true":"false");
        else if (strcmp(field,"is_pulsing")==0)       set_attr(w,"pulse", strcmp(value,"TRUE")==0?"true":"false");
        else if (strcmp(field,"text_color")==0)       set_attr(w,"color",value);
        else if (strcmp(field,"spacing")==0)          set_attr(w,"spacing",value);
        else if (strcmp(field,"border_width")==0)     set_attr(w,"border",value);
        else if (strcmp(field,"group_id")==0)         set_attr(w,"group",value);
        else if (strcmp(field,"icon_name")==0)        set_attr(w,"icon",value);
        else if (strcmp(field,"margin_top")==0 || strcmp(field,"margin_bottom")==0 ||
                 strcmp(field,"margin_left")==0 || strcmp(field,"margin_right")==0)
            set_attr(w,"margin",value); // simplified: all four sides
        return;
    }

    // ── Container additions ──────────────────────────────────────────────────
    if (strstr(t,"add_to_box"))          { parse_add_to_box(t);          return; }
    if (strstr(t,"ADD_TO_WINDOW") ||
        strstr(t,"add_to_window"))       { parse_add_to_window(t);       return; }
    if (strstr(t,"ADD_TO_HEADER_START")||
        strstr(t,"add_to_header_bar_start")) {
        // find widget in second arg
        char tmp[MAX_LINE]; strncpy(tmp,t,MAX_LINE-1);
        const char *lp = strchr(tmp,'(');
        if (lp) {
            lp++;
            char parent[64]={0}; int i=0;
            while (*lp && *lp!=',' && (isalnum((unsigned char)*lp)||*lp=='_') && i<63) parent[i++]=*lp++;
            parent[i]='\0';
            while (*lp && *lp!=',') lp++;
            if (*lp) lp++;
            while (isspace((unsigned char)*lp)) lp++;
            char child[64]={0}; i=0;
            while (*lp && (isalnum((unsigned char)*lp)||*lp=='_') && i<63) child[i++]=*lp++;
            child[i]='\0';
            HtmWidget *cw = find_widget(child);
            if (cw) strncpy(cw->parent, parent, 63);
        }
        return;
    }

    // ── Menu helpers ─────────────────────────────────────────────────────────
    if (strstr(t,"add_check_menu_item") ||
        (strstr(t,"add_menu_item") && !strstr(t,"add_menu_item_with_icon")))
                                         { parse_add_menu_item(t);       return; }
    if (strstr(t,"add_menu_separator"))  { parse_add_menu_separator(t);  return; }
    if (strstr(t,"set_menu_button_menu")){ parse_set_menu_button_menu(t);return; }
}

// ─── HTM emitter ────────────────────────────────────────────────────────────

static void indent(FILE *out, int depth) {
    for (int i = 0; i < depth; i++) fprintf(out, "  ");
}

// Recursively emit a widget and its children
static void emit_widget(FILE *out, int idx, int depth) {
    HtmWidget *w = &widgets[idx];
    const char *tag = w->htm_tag;

    indent(out, depth);

    // Self-closing leaf tags
    int self_close = (!w->is_container &&
                      strcmp(tag,"menu_item")!=0 &&
                      strcmp(tag,"menu_separator")!=0);

    // Special case: menu_separator
    if (strcmp(tag, "menu_separator") == 0) {
        fprintf(out, "<menu_separator/>\n");
        return;
    }

    // Determine if we have a text body instead of attribute
    // (label/text may be emitted as body text for label, button, etc.)
    const char *body_text = NULL;
    int body_attr_idx = -1;
    if (strcmp(tag,"label")==0 || strcmp(tag,"button")==0 ||
        strcmp(tag,"checkbox")==0 || strcmp(tag,"radiobutton")==0 ||
        strcmp(tag,"menu_item")==0 || strcmp(tag,"menu_button")==0) {
        for (int a=0; a<w->attr_count; a++) {
            if (strcmp(w->attrs[a].key,"label")==0 || strcmp(w->attrs[a].key,"text")==0) {
                body_text = w->attrs[a].value;
                body_attr_idx = a;
                break;
            }
        }
    }

    fprintf(out, "<%s", tag);
    for (int a=0; a<w->attr_count; a++) {
        if (a == body_attr_idx) continue; // will be body
        fprintf(out, " %s=\"%s\"", w->attrs[a].key, w->attrs[a].value);
    }

    // Find children
    int has_children = 0;
    for (int j=0; j<widget_count; j++)
        if (strcmp(widgets[j].parent, w->var_name)==0) { has_children=1; break; }

    if (!has_children && !body_text) {
        if (self_close || strcmp(tag,"menu_item")==0)
            fprintf(out, "/>\n");
        else
            fprintf(out, "></%s>\n", tag);
        return;
    }

    fprintf(out, ">\n");

    if (body_text) {
        indent(out, depth+1);
        fprintf(out, "%s\n", body_text);
    }

    for (int j=0; j<widget_count; j++)
        if (strcmp(widgets[j].parent, w->var_name)==0)
            emit_widget(out, j, depth+1);

    indent(out, depth);
    fprintf(out, "</%s>\n", tag);
}

// ─── Main ────────────────────────────────────────────────────────────────────

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr,
            "parser_reverse — C → HTM converter\n"
            "====================================\n"
            "Usage:  %s <input.c> [output.htm]\n\n"
            "Reads a C source file that uses structures.h GTK wrappers\n"
            "and emits the equivalent .htm markup consumed by parser.c\n",
            argv[0]);
        return 1;
    }

    const char *input_c  = argv[1];
    const char *output_h = argc > 2 ? argv[2] : "output.htm";

    FILE *in = fopen(input_c, "r");
    if (!in) { perror(input_c); return 1; }

    printf("Reading %s ...\n", input_c);
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), in))
        parse_line(line);
    fclose(in);

    printf("Found %d widgets\n", widget_count);
    if (widget_count == 0) {
        fprintf(stderr, "No widgets detected. Is this a structures.h-based file?\n");
        return 1;
    }

    FILE *out = fopen(output_h, "w");
    if (!out) { perror(output_h); return 1; }

    // Find roots (parent == "none")
    int roots = 0;
    for (int i=0; i<widget_count; i++)
        if (strcmp(widgets[i].parent,"none")==0) {
            emit_widget(out, i, 0);
            roots++;
        }

    fclose(out);

    if (roots == 0)
        fprintf(stderr, "Warning: no root widgets found – output may be empty.\n");
    else
        printf("HTM written to %s  (%d root widget(s))\n", output_h, roots);

    return 0;
}