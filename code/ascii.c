#include <locale.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#include "termcolor.h"

struct termios oldt;

int width = 50, height = 10;

void restore_terminal(void) {
  // Restore old termios
  tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
  char *buf = NULL;
  size_t size = 0;

  FILE *stream = open_memstream(&buf, &size);
  if (!stream)
    return;

  // Reset ANSI terminal state
  fprintf(stream, "\x1b[?1049l");
  fprintf(stream, "\x1b[0m");   // reset attributes
  fprintf(stream, "\x1b[?25h"); // show cursor
  // fprintf(stream, "\x1b[H");    // move cursor home
  fprintf(stream, "\n"); // ensure shell starts on fresh line
  fclose(stream);        // finalizes buf + size
  write(STDOUT_FILENO, buf, size);
}

void set_raw_mode(bool enable) {
  struct termios t;
  if (enable) {
    tcgetattr(STDIN_FILENO, &oldt);
    t = oldt;
    t.c_lflag &= ~(ICANON | ECHO);
    t.c_cc[VMIN] = 0;
    t.c_cc[VTIME] = 1; // 0.1s timeout
    tcsetattr(STDIN_FILENO, TCSANOW, &t);

    tcflush(STDIN_FILENO, TCIFLUSH); // clear any pending input
    const char *msg = "\x1b[?1049h\x1b[?25l";
    write(STDOUT_FILENO, msg, strlen(msg));
  } else {
    restore_terminal();
  }
}

typedef struct {
  const char *vertical;
  const char *horizontal;
  const char *top_left;
  const char *top_right;
  const char *bottom_left;
  const char *bottom_right;
} border_style;

typedef struct {
  int x;
  int y;
} position;

void render(border_style *style, position *pos, int width, int height) {
  char *buf = NULL;
  size_t size = 0;

  FILE *stream = open_memstream(&buf, &size);
  if (!stream)
    return;

  fprintf(stream, "\x1b[H"); // move cursor to top-leftw
  // fprintf(stream, "\033[2J");

  // Draw frame
  for (int y = 0; y <= height; y++) {
    for (int x = 0; x <= width; x++) {
      if (x == pos->x && y == pos->y) {
        fprintf(stream, "%sX%s", NREDB, CREST);
      } else if (x == 0 && y == 0) {
        fprintf(stream, "%s", style->top_left);
      } else if (x == 0 && y == height) {
        fprintf(stream, "%s", style->bottom_left);
      } else if (x == width && y == height) {
        fprintf(stream, "%s", style->bottom_right);
      } else if (x == width && y == 0) {
        fprintf(stream, "%s", style->top_right);
      } else if (x == 0 || x == width) {
        fprintf(stream, "%s", style->vertical);
      } else if (y == 0 || y == height) {
        fprintf(stream, "%s", style->horizontal);
      } else {
        fprintf(stream, " ");
      }
    }
    fprintf(stream, "\n");
  }
  for (int x = 0; x <= width; x++) {
    fprintf(stream, " ");
  }

  fprintf(stream, "\x1b[H\033[2C\x1b[30;47m(%dx%d)\x1b[0m", width,
          height); // move cursor to top-left
  fclose(stream);  // finalizes buf + size

  write(STDOUT_FILENO, buf, size);
  free(buf);
}

border_style style = {};
position player_pos = {};
static void handle_kill(int sig) {
  restore_terminal();
  exit(0);
}
static void handle_suspend(int sig) {
  set_raw_mode(false);
  // reset disposition so we don’t recurse
  signal(SIGTSTP, SIG_DFL);

  // actually stop ourselves
  raise(SIGTSTP);
}
static void handle_continue(int sig) { set_raw_mode(true); }
static void handle_winch(int sig) {
  struct winsize w;
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0) {
    width = w.ws_col - 1;
    height = w.ws_row - 2;
    render(&style, &player_pos, width, height);
  }
}
int main() {
  atexit(restore_terminal);
  setlocale(LC_ALL, "");
  set_raw_mode(true);

  player_pos.x = 5;
  player_pos.y = 5;

  struct winsize w;
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == -1) {
    perror("ioctl");
    return 1;
  }

  width = w.ws_col - 1;
  height = w.ws_row - 2;
  struct sigaction sa = {0};
  sa.sa_handler = handle_winch;
  sigaction(SIGWINCH, &sa, NULL);
  struct sigaction sb = {0};
  sb.sa_handler = handle_kill;
  sigaction(SIGINT, &sb, NULL);
  sigaction(SIGKILL, &sb, NULL);
  sigaction(SIGQUIT, &sb, NULL);
  struct sigaction sc = {0};
  sc.sa_handler = handle_suspend;
  sigaction(SIGTSTP, &sc, NULL);
  struct sigaction sd = {0};
  sd.sa_handler = handle_continue;
  sigaction(SIGCONT, &sd, NULL);

  style.vertical = "│";
  style.horizontal = "─";
  style.top_left = "┌";
  style.top_right = "┐";
  style.bottom_left = "└";
  style.bottom_right = "┘";

  const char *msg = "\x1b[?1049h";
  write(STDOUT_FILENO, msg, strlen(msg));

  char name[] = "Hallo";

  for (;;) {
    render(&style, &player_pos, width, height);
    char c;
    do {
      int n = read(STDIN_FILENO, &c, 1);
      if (n == 1) {
        switch (c) {
        case 'q':
          goto done;
        case 'w':
          player_pos.y--;
          break;
        case 's':
          player_pos.y++;
          break;
        case 'a':
          player_pos.x--;
          break;
        case 'd':
          player_pos.x++;
          break;
        }

        // tcflush(STDIN_FILENO, TCIFLUSH);
        if (player_pos.x < 1) {
          player_pos.x = 1;
        }
        if (player_pos.y < 1) {
          player_pos.y = 1;
        }
        if (player_pos.x > width - 1) {
          player_pos.x = width - 1;
        }
        if (player_pos.y > height - 1) {
          player_pos.y = height - 1;
        }
      } else {
        break;
      }
    } while (true);
    usleep(50000);
  }

done:
  set_raw_mode(false);

  return 0;
}
