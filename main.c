#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

#define INPUT_HEIGHT 25
#define BUTTON_WIDTH 80
#define BUTTON_HEIGHT 25
#define HISTORY_SIZE 10

char history[HISTORY_SIZE][256];
int history_index = 0;
int current_history_index = 0;
int total_history = 0;
pthread_mutex buffer_mutex;

// Helper function to execute a command
void execute_command(const char *command, char *output, size_t max_output) {
    FILE *fp = popen(command, "r");
    if (fp == NULL) {
        snprintf(output, max_output, "Error: Failed to execute command.\n");
        return;
    }

    size_t len = 0;
    char buffer[256];
    while (fgets(buffer, sizeof(buffer), fp) != NULL && len < max_output) {
        strncat(output, buffer, max_output - len - 1);
        len = strlen(output);
    }
    pclose(fp);
}

// Function to save output to a file
void save_output_to_file(const char *output) {
    FILE *file = fopen("output.txt", "w");
    if (file == NULL) {
        perror("Error saving output to file");
        return;
    }
    fputs(output, file);
    fclose(file);
}

// Thread function for executing commands
void *execute_command_thread(void *args) {
    char *command = (char *)args;
    static char output[4096];
    memset(output, 0, sizeof(output));
    execute_command(command, output, sizeof(output));
    printf("Command Output:\n%s\n", output); // Output to console
    save_output_to_file(output); // Save output to file
    return NULL;
}

int main() {
    Display *display;
    Window window, input_window, output_window, button_window, save_button;
    XEvent event;
    GC gc;
    XFontStruct *font;
    int screen;
    char command[256] = {0};
    char output[4096] = {0};

    // Initialize Xlib
    display = XOpenDisplay(NULL);
    if (display == NULL) {
        fprintf(stderr, "Unable to open X display.\n");
        return 1;
    }

    screen = DefaultScreen(display);
    int width = 800, height = 600;
    window = XCreateSimpleWindow(display, RootWindow(display, screen), 100, 100, width, height, 1,
                                 BlackPixel(display, screen), WhitePixel(display, screen));

    // Set window properties
    XSetStandardProperties(display, window, "Enhanced Shell GUI", "ShellGUI", None, NULL, 0, NULL);
    XSelectInput(display, window, ExposureMask | KeyPressMask | ButtonPressMask | StructureNotifyMask);
    XMapWindow(display, window);

    // Create input text field
    input_window = XCreateSimpleWindow(display, window, 10, 10, width - 220, INPUT_HEIGHT, 1,
                                       BlackPixel(display, screen), WhitePixel(display, screen));
    XSelectInput(display, input_window, ExposureMask | KeyPressMask);
    XMapWindow(display, input_window);

    // Create output text area
    output_window = XCreateSimpleWindow(display, window, 10, 50, width - 20, height - 100, 1,
                                        BlackPixel(display, screen), WhitePixel(display, screen));
    XSelectInput(display, output_window, ExposureMask);
    XMapWindow(display, output_window);

    // Create "Run" button
    button_window = XCreateSimpleWindow(display, window, width - 200, 10, BUTTON_WIDTH, BUTTON_HEIGHT, 1,
                                        BlackPixel(display, screen), WhitePixel(display, screen));
    XSelectInput(display, button_window, ButtonPressMask | ExposureMask);
    XMapWindow(display, button_window);

    // Create "Save Output" button
    save_button = XCreateSimpleWindow(display, window, width - 100, 10, BUTTON_WIDTH, BUTTON_HEIGHT, 1,
                                      BlackPixel(display, screen), WhitePixel(display, screen));
    XSelectInput(display, save_button, ButtonPressMask | ExposureMask);
    XMapWindow(display, save_button);

    // Create graphics context
    gc = XCreateGC(display, window, 0, 0);
    font = XLoadQueryFont(display, "fixed");
    XSetFont(display, gc, font->fid);

    // Event loop
    while (1) {
        XNextEvent(display, &event);
        if (event.type == Expose) {
            if (event.xexpose.window == button_window) {
                XDrawString(display, button_window, gc, 10, 15, "Run", 3);
            } else if (event.xexpose.window == save_button) {
                XDrawString(display, save_button, gc, 10, 15, "Save", 4);
            } else if (event.xexpose.window == output_window) {
                XDrawString(display, output_window, gc, 10, 20, output, strlen(output));
            }
        } else if (event.type == KeyPress) {
            KeySym keysym;
            char buffer[1];
            XLookupString(&event.xkey, buffer, sizeof(buffer), &keysym, NULL);
            if (keysym == XK_Return) {
                // Execute command when Enter is pressed
                pthread_t thread_id;
                pthread_create(&thread_id, NULL, execute_command_thread, (void *)command);
                pthread_detach(thread_id);
                memset(command, 0, sizeof(command));
            } else if (keysym == XK_BackSpace) {
                size_t len = strlen(command);
                if (len > 0) {
                    command[len - 1] = '\0';
                }
            } else if (keysym == XK_Up) {
                // Navigate command history (Up)
                if (current_history_index > 0) {
                    current_history_index--;
                    strncpy(command, history[current_history_index], sizeof(command) - 1);
                }
            } else if (keysym == XK_Down) {
                // Navigate command history (Down)
                if (current_history_index < total_history - 1) {
                    current_history_index++;
                    strncpy(command, history[current_history_index], sizeof(command) - 1);
                }
            } else {
                strncat(command, buffer, sizeof(command) - strlen(command) - 1);
            }
            XClearWindow(display, input_window);
            XDrawString(display, input_window, gc, 10, 15, command, strlen(command));
        } else if (event.type == ButtonPress) {
            if (event.xbutton.window == button_window) {
                // Execute command when "Run" button is clicked
                pthread_t thread_id;
                pthread_create(&thread_id, NULL, execute_command_thread, (void *)command);
                pthread_detach(thread_id);
                memset(command, 0, sizeof(command));
            } else if (event.xbutton.window == save_button) {
                // Save output when "Save" button is clicked
                save_output_to_file(output);
            }
        }
    }

    // Cleanup
    XUnloadFont(display, font->fid);
    XFreeGC(display, gc);
    XDestroyWindow(display, window);
    XCloseDisplay(display);
    return 0;
}
