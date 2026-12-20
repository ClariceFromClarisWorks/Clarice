#ifndef PARSER_H
#define PARSER_H

#include <stdio.h>
#include <mrsh/buffer.h>
#include <mrsh/parser.h>

enum symbol_name {
	EOF_TOKEN,
	TOKEN,

	NEWLINE,

	// The following are the operators (see XBD Operator) containing more than
	// one character.

	AND_IF,
	OR_IF,
	DSEMI,

	DLESS,
	DGREAT,
	LESSAND,
	GREATAND,
	LESSGREAT,
	DLESSDASH,

	CLOBBER,
};

struct symbol {
	enum symbol_name name;
	char *str;
};

extern const struct symbol operators[];
extern const size_t operators_len;
extern const size_t operators_max_str_len;

extern const char *keywords[];
extern const size_t keywords_len;

struct mrsh_parser {
	int fd; // can be -1
	long (*reader)(int, char *, size_t);
	struct mrsh_buffer *in_buf; // can be NULL
	bool eof;
	bool oom;
	int (*cancel)(void);

	struct mrsh_buffer buf; // internal read buffer
	size_t read_pos; // consumed prefix; compact only for refill or alias replacement
	struct mrsh_position pos;

	struct {
		char *msg;
		struct mrsh_position pos;
	} error;

	bool has_sym;
	enum symbol_name sym;

	struct mrsh_array here_documents;
	bool continuation_line;
	bool line_mode; // mrsh_parse_line also accepts buffered input

	mrsh_parser_alias_func alias;
	void *alias_user_data;
	size_t alias_tail; // Clarice: unread original suffix after a replacement

	int arith_nested_parens;
};

typedef struct mrsh_word *(*word_func)(struct mrsh_parser *parser, char end);

static inline char *parser_data(struct mrsh_parser *parser) {
	return parser->buf.data + parser->read_pos;
}
void parser_compact(struct mrsh_parser *parser);

size_t parser_peek(struct mrsh_parser *parser, char *buf, size_t size);
char parser_peek_char(struct mrsh_parser *parser);
size_t parser_read(struct mrsh_parser *parser, char *buf, size_t size);
char parser_read_char(struct mrsh_parser *parser);
bool token(struct mrsh_parser *parser, const char *str,
	struct mrsh_range *range);
bool expect_token(struct mrsh_parser *parser, const char *str,
	struct mrsh_range *range);
char *read_token(struct mrsh_parser *parser, size_t len,
	struct mrsh_range *range);
void read_continuation_line(struct mrsh_parser *parser);
/* These helpers consume the passed ownership on either success or failure. */
bool parser_word_add(struct mrsh_parser *,struct mrsh_array *,struct mrsh_word *);
struct mrsh_word_string *parser_string(struct mrsh_parser *,char *,bool);
struct mrsh_word_list *parser_words(struct mrsh_parser *,struct mrsh_array *,bool);
bool parser_enter(struct mrsh_parser *);
void parser_leave(void);
void parser_oom(struct mrsh_parser *parser);
void parser_set_error(struct mrsh_parser *parser, const char *msg);
void parser_begin(struct mrsh_parser *parser);
bool is_operator_start(char c);
enum symbol_name get_symbol(struct mrsh_parser *parser);
/**
 * Invalidates the current symbol. Should be used each time manual
 * parser_read calls are performed.
 */
void consume_symbol(struct mrsh_parser *parser);
bool symbol(struct mrsh_parser *parser, enum symbol_name sym);
bool eof(struct mrsh_parser *parser);
bool newline(struct mrsh_parser *parser);
void linebreak(struct mrsh_parser *parser);
bool newline_list(struct mrsh_parser *parser);

size_t peek_name(struct mrsh_parser *parser, bool in_braces);
size_t peek_word(struct mrsh_parser *parser, char end);
struct mrsh_word *expect_dollar(struct mrsh_parser *parser);
struct mrsh_word *back_quotes(struct mrsh_parser *parser);
struct mrsh_word *word(struct mrsh_parser *parser, char end);
struct mrsh_word *arithmetic_word(struct mrsh_parser *parser, char end);
struct mrsh_word *parameter_expansion_word(struct mrsh_parser *parser);

#endif
