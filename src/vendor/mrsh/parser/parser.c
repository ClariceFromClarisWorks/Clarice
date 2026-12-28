#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <mrsh/buffer.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "ast.h"
#include "parser.h"

#define READ_SIZE 4096

// Keep sorted from the longest to the shortest
const struct symbol operators[] = {
	{ DLESSDASH, "<<-" },
	{ AND_IF, "&&" },
	{ OR_IF, "||" },
	{ DSEMI, ";;" },
	{ DLESS, "<<" },
	{ DGREAT, ">>" },
	{ LESSAND, "<&" },
	{ GREATAND, ">&" },
	{ LESSGREAT, "<>" },
	{ CLOBBER, ">|" },
};

const size_t operators_len = sizeof(operators) / sizeof(operators[0]);
const size_t operators_max_str_len = 3;

const char *keywords[] = {
	"if",
	"then",
	"else",
	"elif",
	"fi",
	"do",
	"done",

	"case",
	"esac",
	"while",
	"until",
	"for",

	"{",
	"}",
	"!",
	"in",
};

const size_t keywords_len = sizeof(keywords) / sizeof(keywords[0]);

static struct mrsh_parser *parser_create(void) {
	struct mrsh_parser *parser = calloc(1, sizeof(struct mrsh_parser));
	if (!parser) return NULL;
	parser->fd = -1;
	parser->pos.line = parser->pos.column = 1;
	return parser;
}

struct mrsh_parser *mrsh_parser_with_fd(int fd) {
	struct mrsh_parser *parser = parser_create();
	if (!parser) return NULL;
	parser->fd = fd;
	return parser;
}

struct mrsh_parser *mrsh_parser_with_reader(int fd, long (*reader)(int, char *, size_t)) {
	struct mrsh_parser *parser = mrsh_parser_with_fd(fd);
	if (parser) parser->reader = reader;
	return parser;
}

struct mrsh_parser *mrsh_parser_with_data(const char *buf, size_t len) {
	struct mrsh_parser *parser = parser_create();
	if (!parser) return NULL;
	if (!mrsh_buffer_append(&parser->buf, buf, len) ||
		!mrsh_buffer_append_char(&parser->buf, '\0')) {
		mrsh_parser_destroy(parser); return NULL;
	}
	return parser;
}

struct mrsh_parser *mrsh_parser_with_buffer(struct mrsh_buffer *buf) {
	struct mrsh_parser *parser = parser_create();
	if (!parser) return NULL;
	parser->in_buf = buf;
	return parser;
}

void mrsh_parser_destroy(struct mrsh_parser *parser) {
	if (parser == NULL) {
		return;
	}
	mrsh_buffer_finish(&parser->buf);
	mrsh_array_finish(&parser->here_documents);
	free(parser->error.msg);
	free(parser);
}

static ssize_t parser_peek_fd(struct mrsh_parser *parser, size_t size) {
	assert(parser->reader || parser->fd >= 0);
	size_t block = parser->reader ? 128 : READ_SIZE;

	size_t n_read = 0;
	while (n_read < size) {
		char *dst = mrsh_buffer_reserve(&parser->buf, block);
		if (!dst) {parser_oom(parser); return -1;}

		errno = 0;
		ssize_t n = parser->reader ? parser->reader(parser->fd, dst, block)
		                           : read(parser->fd, dst, block);
		if (n < 0 && !parser->reader && errno == EINTR) {
			continue;
		} else if (n < 0) {
			return -1;
		} else if (n == 0) {
			break;
		}

		parser->buf.len += n;
		n_read += n;
	}

	return n_read;
}

static ssize_t parser_peek_buffer(struct mrsh_parser *parser, size_t size) {
	assert(parser->in_buf != NULL);

	size_t n_read = parser->in_buf->len;
	if (n_read == 0) {
		return 0;
	}

	if (parser->buf.len == 0) {
		// Move data from one buffer to the other
		mrsh_buffer_finish(&parser->buf);
		memcpy(&parser->buf, parser->in_buf, sizeof(struct mrsh_buffer));
		memset(parser->in_buf, 0, sizeof(struct mrsh_buffer));
	} else {
		if (!mrsh_buffer_append(&parser->buf, parser->in_buf->data, n_read)) {parser_oom(parser); return -1;}
		parser->in_buf->len = 0;
	}

	return n_read;
}

void parser_compact(struct mrsh_parser *parser) {
	if (!parser->read_pos) return;
	parser->buf.len -= parser->read_pos;
	memmove(parser->buf.data, parser_data(parser), parser->buf.len);
	parser->read_pos = 0;
}

size_t parser_peek(struct mrsh_parser *parser, char *buf, size_t size) {
	if (buf) memset(buf, 0, size);
	if (parser->oom) return 0;
	if (size > parser->buf.len - parser->read_pos) {
		parser_compact(parser);
		size_t n_more = size - parser->buf.len;

		ssize_t n_read;
		if (parser->eof) {
			n_read = 0;
		} else if (parser->reader || parser->fd >= 0) {
			n_read = parser_peek_fd(parser, n_more);
		} else if (parser->in_buf != NULL) {
			n_read = parser_peek_buffer(parser, n_more);
		} else {
			n_read = 0;
		}

		if (n_read < 0) {
			parser_set_error(parser, "failed to read");
			return 0; // TODO: better error handling
		}

		if ((size_t)n_read < n_more) {
			if (!parser->eof) {
				if (!mrsh_buffer_append_char(&parser->buf, '\0')) {parser_oom(parser); return 0;}
				parser->eof = true;
			}
			size = parser->buf.len;
		}
	}

	if (buf != NULL) {
		memcpy(buf, parser_data(parser), size);
	}
	return size;
}

char parser_peek_char(struct mrsh_parser *parser) {
	/* Most token tests inspect a byte already in memory. Refill through
	 * parser_peek before taking the address of any new buffer. */
	if (!parser->oom && parser->read_pos < parser->buf.len)
		return *parser_data(parser);
	return parser_peek(parser, NULL, 1) ? *parser_data(parser) : '\0';
}

size_t parser_read(struct mrsh_parser *parser, char *buf, size_t size) {
	size_t n = parser_peek(parser, buf, size);
	if (n > 0) {
		if (memchr(parser_data(parser), '\0', n)) {
			parser_set_error(parser, "unexpected end of input");
			return 0;
		}
		for (size_t i = 0; i < n; ++i) {
			++parser->pos.offset;
			if (parser_data(parser)[i] == '\n') {
				++parser->pos.line;
				parser->pos.column = 1;
			} else {
				++parser->pos.column;
			}
		}
		parser->read_pos += n;

		parser->continuation_line = false;
	}
	return n;
}

char parser_read_char(struct mrsh_parser *parser) {
	char c = '\0';
	parser_read(parser, &c, sizeof(char));
	return c;
}

void read_continuation_line(struct mrsh_parser *parser) {
	char c = parser_read_char(parser);
	if (parser->oom) return;
	assert(c == '\n');
	parser->continuation_line = true;
}

bool is_operator_start(char c) {
	switch (c) {
	case '&':
	case '|':
	case ';':
	case '<':
	case '>':
		return true;
	default:
		return false;
	}
}

/* Shared across nested substitution parsers: recursion consumes the same
 * Macintosh application stack even when a new parser object is used. */
static unsigned int parser_depth;
bool parser_enter(struct mrsh_parser *parser) {
 if (parser_depth >= 32) {
  parser_set_error(parser, "parser recursion limit (32)");
  return false;
 }
 ++parser_depth;
 return true;
}
void parser_leave(void) { assert(parser_depth > 0); --parser_depth; }

void parser_oom(struct mrsh_parser *parser) { parser->oom=true; parser->error.pos=parser->pos; }

void parser_set_error(struct mrsh_parser *parser, const char *msg) {
	if (msg != NULL) {
		if (parser->error.msg != NULL) {
			return;
		}

		parser->here_documents.len = 0;
		parser->error.pos = parser->pos;
		parser->error.msg = strdup(msg);
		if (!parser->error.msg) parser_oom(parser);
	} else {
		free(parser->error.msg);

		parser->error.pos = (struct mrsh_position){0};
		parser->error.msg = NULL;
	}
}

const char *mrsh_parser_error(struct mrsh_parser *parser,
		struct mrsh_position *pos) {
	if (!parser) return "out of memory";
	if (pos != NULL) {
		*pos = parser->error.pos;
	}
	return parser->oom ? "out of memory" : parser->error.msg;
}

void parser_begin(struct mrsh_parser *parser) {
	parser_set_error(parser, NULL);
	parser->continuation_line = false;
}

// See section 2.3 Token Recognition
static void next_symbol(struct mrsh_parser *parser) {
	parser->has_sym = true;
again:;
	char c = parser_peek_char(parser);

	if (c == '\0') {
		parser->sym = EOF_TOKEN;
		return;
	}
	if (c == '\n') {
		parser->sym = NEWLINE;
		return;
	}

	if (is_operator_start(c)) {
		for (size_t i = 0; i < operators_len; ++i) {
			const char *str = operators[i].str;

			size_t j;
			for (j = 0; str[j] != '\0'; ++j) {
				size_t n = j + 1;
				size_t n_read = parser_peek(parser, NULL, n);
				if (n != n_read || parser_data(parser)[j] != str[j]) {
					break;
				}
			}

			if (str[j] == '\0') {
				parser->sym = operators[i].name;
				return;
			}
		}
	}

	if (isblank(c)) {
		parser_read_char(parser);
		goto again;
	}

	if (c == '#') {
		while (true) {
			char c = parser_peek_char(parser);
			if (c == '\0' || c == '\n') {
				break;
			}
			parser_read_char(parser);
		}
		goto again;
	}

	parser->sym = TOKEN;
}

enum symbol_name get_symbol(struct mrsh_parser *parser) {
	if (parser->oom) return EOF_TOKEN;
	if (!parser->has_sym) {
		next_symbol(parser);
	}
	return parser->sym;
}

void consume_symbol(struct mrsh_parser *parser) {
	parser->has_sym = false;
}

bool symbol(struct mrsh_parser *parser, enum symbol_name sym) {
	return get_symbol(parser) == sym;
}

bool eof(struct mrsh_parser *parser) {
	return symbol(parser, EOF_TOKEN);
}

bool newline(struct mrsh_parser *parser) {
	if (!symbol(parser, NEWLINE)) {
		return false;
	}
	char c = parser_read_char(parser);
	if (parser->oom) return false;
	assert(c == '\n');
	consume_symbol(parser);
	return true;
}

void linebreak(struct mrsh_parser *parser) {
	while (newline(parser)) {
		// This space is intentionally left blank
	}
}

bool newline_list(struct mrsh_parser *parser) {
	if (!newline(parser)) {
		return false;
	}

	linebreak(parser);
	return true;
}

bool mrsh_parser_eof(struct mrsh_parser *parser) {
	return parser->has_sym && parser->sym == EOF_TOKEN;
}

void mrsh_parser_set_alias_func(struct mrsh_parser *parser,
		mrsh_parser_alias_func alias, void *user_data) {
	parser->alias_tail = 0;
	parser->alias = alias;
	parser->alias_user_data = user_data;
}

bool mrsh_parser_continuation_line(struct mrsh_parser *parser) {
	return parser->continuation_line;
}

void mrsh_parser_reset(struct mrsh_parser *parser) {
	parser->buf.len = 0;
	parser->read_pos = 0;
	parser->alias_tail = 0;
	parser->oom = false;
	parser_set_error(parser,NULL);
	parser->has_sym = false;
	parser->pos = (struct mrsh_position){0};
}

bool parser_word_add(struct mrsh_parser *p,struct mrsh_array *a,struct mrsh_word *w) {
 /* A NULL child can be an already-diagnosed syntax error, not a failed
  * array allocation. Preserve its cause; real allocation failures stay sticky. */
 if(!w){if(!p->error.msg&&!p->oom)parser_oom(p);return false;}
 if(mrsh_array_add(a,w)>=0)return true;
 mrsh_word_destroy(w);parser_oom(p);return false;
}
struct mrsh_word_string *parser_string(struct mrsh_parser *p,char *s,bool q) {
 struct mrsh_word_string *w=s?mrsh_word_string_create(s,q):NULL;
 if(!w){free(s);parser_oom(p);}return w;
}
struct mrsh_word_list *parser_words(struct mrsh_parser *p,struct mrsh_array *a,bool q) {
 struct mrsh_word_list *w=mrsh_word_list_create(a,q);
 if(!w){word_array_finish(a);parser_oom(p);}else memset(a,0,sizeof *a);
 return w;
}
