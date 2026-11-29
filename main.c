#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <sys/endian.h>
#include <string.h>
#include <math.h>
#include "sprites.h"

struct Pixel {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
};

struct PixelData {
  struct Pixel* data;
  uint32_t height;
  uint32_t width;
};

enum PieceType { EMPTY, PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING };
enum PieceColor { WHITE, BLACK };

struct Piece {
  enum PieceType type;
  enum PieceColor color;
};

static const char *const *get_sprite(enum PieceType type) {
  switch (type) {
    case PAWN:   return pawn_sprite;
    case KNIGHT: return knight_sprite;
    case BISHOP: return bishop_sprite;
    case ROOK:   return rook_sprite;
    case QUEEN:  return queen_sprite;
    case KING:   return king_sprite;
    default:     return NULL;
  }
}

struct PieceColors {
  struct Pixel shadow;
  struct Pixel base;
  struct Pixel highlight;
  struct Pixel outline;
};

static uint8_t sprite_alpha(const char *const *sprite, int x, int y) {
  if (x < 0 || y < 0 || x >= SPRITE_SIZE || y >= SPRITE_SIZE) {
    return 0;
  }
  char c = sprite[y][x];
  int v;
  if (c >= '0' && c <= '9') {
    v = c - '0';
  } else if (c >= 'a' && c <= 'f') {
    v = c - 'a' + 10;
  } else {
    return 0;
  }
  return (uint8_t)(v * 17);
}

static struct Pixel lerp_pixel(struct Pixel a, struct Pixel b, double t) {
  return (struct Pixel){
    .red = (uint8_t)(a.red + (b.red - a.red) * t),
    .green = (uint8_t)(a.green + (b.green - a.green) * t),
    .blue = (uint8_t)(a.blue + (b.blue - a.blue) * t),
  };
}

static struct Pixel shade_pixel(struct PieceColors colors, double t) {
  if (t < 0.5) {
    return lerp_pixel(colors.shadow, colors.base, t * 2.0);
  }
  return lerp_pixel(colors.base, colors.highlight, (t - 0.5) * 2.0);
}

static void blend_pixel(struct Pixel *dst, struct Pixel src, uint8_t alpha) {
  uint32_t inv = 255 - alpha;
  dst->red = (uint8_t)((src.red * alpha + dst->red * inv) / 255);
  dst->green = (uint8_t)((src.green * alpha + dst->green * inv) / 255);
  dst->blue = (uint8_t)((src.blue * alpha + dst->blue * inv) / 255);
}

static void draw_sprite(
    struct Pixel *data, uint32_t width, uint32_t height,
    int x0, int y0, int tile_size,
    const char *const *sprite, struct PieceColors colors,
    int inset_x, int inset_y) {
  int inner_width = tile_size - 2 * inset_x;
  int inner_height = tile_size - 2 * inset_y;
  if (inner_width <= 0) {
    inset_x = 0;
    inner_width = tile_size;
  }
  if (inner_height <= 0) {
    inset_y = 0;
    inner_height = tile_size;
  }

  for (int sy = inset_y; sy < tile_size - inset_y; sy++) {
    for (int sx = inset_x; sx < tile_size - inset_x; sx++) {
      int px = x0 + sx;
      int py = y0 + sy;
      if (px < 0 || py < 0 || px >= (int)width || py >= (int)height) {
        continue;
      }

      int vx = (sx - inset_x) * SPRITE_SIZE / inner_width;
      int vy = (tile_size - 1 - inset_y - sy) * SPRITE_SIZE / inner_height;
      uint8_t alpha = sprite_alpha(sprite, vx, vy);
      struct Pixel *pixel = &data[py * width + px];

      if (alpha > 0) {
        double t = inner_height > 1 ? (double)(sy - inset_y) / (inner_height - 1) : 1.0;
        struct Pixel color = shade_pixel(colors, t);
        blend_pixel(pixel, color, alpha);
      } else {
        uint8_t outline_alpha = 0;
        for (int dy = -2; dy <= 2; dy++) {
          for (int dx = -2; dx <= 2; dx++) {
            uint8_t neighbor = sprite_alpha(sprite, vx + dx, vy + dy);
            if (neighbor > outline_alpha) {
              outline_alpha = neighbor;
            }
          }
        }
        if (outline_alpha > 0) {
          blend_pixel(pixel, colors.outline, outline_alpha);
        }
      }
    }
  }
}

static void init_board(struct Piece board[8][8]) {
  static const char *const initial_board[8] = {
    "RNBQKBNR",
    "PPPPPPPP",
    "........",
    "........",
    "........",
    "........",
    "pppppppp",
    "rnbqkbnr",
  };

  for (int row = 0; row < 8; row++) {
    for (int col = 0; col < 8; col++) {
      char c = initial_board[row][col];
      struct Piece piece = { .type = EMPTY, .color = WHITE };

      switch (c) {
        case 'P': piece.type = PAWN;   piece.color = WHITE; break;
        case 'N': piece.type = KNIGHT; piece.color = WHITE; break;
        case 'B': piece.type = BISHOP; piece.color = WHITE; break;
        case 'R': piece.type = ROOK;   piece.color = WHITE; break;
        case 'Q': piece.type = QUEEN;  piece.color = WHITE; break;
        case 'K': piece.type = KING;   piece.color = WHITE; break;
        case 'p': piece.type = PAWN;   piece.color = BLACK; break;
        case 'n': piece.type = KNIGHT; piece.color = BLACK; break;
        case 'b': piece.type = BISHOP; piece.color = BLACK; break;
        case 'r': piece.type = ROOK;   piece.color = BLACK; break;
        case 'q': piece.type = QUEEN;  piece.color = BLACK; break;
        case 'k': piece.type = KING;   piece.color = BLACK; break;
        default: break;
      }

      board[row][col] = piece;
    }
  }
}

static void draw_pieces(
    struct Pixel *data, uint32_t width, uint32_t height,
    struct Piece board[8][8]) {
  uint32_t tile_size = width / 8;

  for (int row = 0; row < 8; row++) {
    for (int col = 0; col < 8; col++) {
      struct Piece piece = board[row][col];
      if (piece.type == EMPTY) {
        continue;
      }

      const char *const *sprite = get_sprite(piece.type);
      if (sprite == NULL) {
        continue;
      }

      static const struct PieceColors white_colors = {
        .shadow = { .red = 205, .green = 188, .blue = 162 },
        .base = { .red = 248, .green = 245, .blue = 235 },
        .highlight = { .red = 255, .green = 252, .blue = 245 },
        .outline = { .red = 70, .green = 55, .blue = 40 },
      };
      static const struct PieceColors black_colors = {
        .shadow = { .red = 20, .green = 18, .blue = 15 },
        .base = { .red = 45, .green = 38, .blue = 32 },
        .highlight = { .red = 80, .green = 68, .blue = 55 },
        .outline = { .red = 220, .green = 205, .blue = 180 },
      };
      struct PieceColors colors = piece.color == WHITE ? white_colors : black_colors;

      int inset = tile_size / 10;
      int inset_x = inset;
      int inset_y = inset;
      if (piece.type == KING) {
        inset_x = tile_size / 20;
      } else if (piece.type == PAWN) {
        inset_x = tile_size / 7;
        inset_y = tile_size / 7;
      }

      draw_sprite(data, width, height,
                  col * tile_size, row * tile_size,
                  tile_size, sprite, colors, inset_x, inset_y);
    }
  }
}

int write_bmp(struct PixelData pixel_data, FILE* file) {
  uint32_t bmp_header_size = 14;
  uint32_t dib_header_size = 40;
  uint32_t header_size = bmp_header_size + dib_header_size;
  uint16_t bits_per_pixel = sizeof(struct Pixel) * 8;
  uint32_t row_size = ceil((double)(bits_per_pixel * pixel_data.width) / 32) * 4;
  uint32_t data_size = pixel_data.height * row_size;
  uint32_t total_size = htole32(header_size + data_size);
  uint32_t bf_reserved = 0;
  uint16_t color_planes = 1; // Number of color planes being used
  uint32_t pixel_format = 0; // BI_RGB, no pixel array compression
  uint32_t resolution_h = 2835; // Print resolution of the image
  uint32_t resolution_v = 2835; // 72 DPI * 39.3701 in/m
  uint32_t num_colors = 0; // Number of colors in the palette
  uint32_t important_colors = 0; // All colors are important

  // File header
  fputs("BM", file); // ID Field
  fwrite(&total_size, sizeof(total_size), 1, file); // Size of the BMP file
  fwrite(&bf_reserved, sizeof(bf_reserved), 1, file); // bfReserved1 and bfReserved2
  fwrite(&header_size, sizeof(header_size), 1, file); // Offset to pixel array

  // DIB Header
  fwrite(&dib_header_size, sizeof(dib_header_size), 1, file);
  fwrite(&pixel_data.width, sizeof(pixel_data.width), 1, file);
  fwrite(&pixel_data.height, sizeof(pixel_data.height), 1, file);
  fwrite(&color_planes, sizeof(color_planes), 1, file);
  fwrite(&bits_per_pixel, sizeof(bits_per_pixel), 1, file);
  fwrite(&pixel_format, sizeof(pixel_format), 1, file);
  fwrite(&data_size, sizeof(data_size), 1, file);
  fwrite(&resolution_h, sizeof(resolution_h), 1, file);
  fwrite(&resolution_v, sizeof(resolution_v), 1, file);
  fwrite(&num_colors, sizeof(num_colors), 1, file);
  fwrite(&important_colors, sizeof(important_colors), 1, file);

  uint8_t *row = malloc(row_size);
  if (row == NULL) {
    return 1;
  }

  for (uint32_t i = 0; i < pixel_data.height; i++) {
    uint8_t *p = row;
    for (uint32_t j = 0; j < pixel_data.width; j++) {
      struct Pixel px = pixel_data.data[i * pixel_data.width + j];
      *p++ = px.blue;
      *p++ = px.green;
      *p++ = px.red;
    }

    memset(p, 0, row_size - (uint32_t)(p - row));

    if (fwrite(row, 1, row_size, file) != row_size) {
      free(row);
      return 1;
    }
  }

  free(row);
  return 0;
}

int draw_chess_board(struct Pixel* data, uint32_t width, uint32_t height) {
  if (width != height || width < 8 || height < 8 ||
    width % 8 != 0 || height % 8 != 0) {
    return 1;
  }
  uint32_t tile_size = width / 8;
  struct Pixel light_square = { .red = 240, .green = 217, .blue = 181 };
  struct Pixel dark_square = { .red = 181, .green = 136, .blue = 99 };
  for (uint32_t i = 0; i < height; i++) {
    for (uint32_t j = 0; j < width; j++) {
      if ((int)(floor(i / tile_size) + floor(j / tile_size)) % 2 == 1) {
        data[i * width + j] = light_square;
      } else {
        data[i * width + j] = dark_square;
      }
    }
  }
  return 0;
}

int main() {
  FILE* file = fopen("image.bmp", "w");
  if (file == NULL) {
    printf("File error");
    return 1;
  }

  struct PixelData image;
  image.height = 512;
  image.width = 512;
  
  uint32_t num_pixels = image.width * image.height;
  struct Pixel* data = calloc(num_pixels, sizeof(struct Pixel));
  if (data == NULL) {
    printf("Allocation error");
    return 1;
  }
  if (draw_chess_board(data, image.width, image.height) != 0) {
    printf("Draw error");
    return 1;
  }

  struct Piece board[8][8];
  init_board(board);
  draw_pieces(data, image.width, image.height, board);

  image.data = data;
  int result = write_bmp(image, file);
  fclose(file);
  free(data);
  return result;
}
