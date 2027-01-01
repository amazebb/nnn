/*
 * BSD 2-Clause License
 *
 * Copyright (C) 2014-2016, Lazaros Koromilas <lostd@2f30.org>
 * Copyright (C) 2014-2016, Dimitris Papastamos <sin@2f30.org>
 * Copyright (C) 2016-2026, Arun Prakash Jana <engineerarun@gmail.com>
 * Copyright (C) 2026, amazebb
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * * Redistributions of source code must retain the above copyright notice, this
 *   list of conditions and the following disclaimer.
 *
 * * Redistributions in binary form must reproduce the above copyright notice,
 *   this list of conditions and the following disclaimer in the documentation
 *   and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#define _FILE_OFFSET_BITS 64 /* Support large files on 32-bit glibc */

#if defined(__linux__) || defined(MINGW) || defined(__MINGW32__) \
	|| defined(__MINGW64__) || defined(__CYGWIN__)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifdef __linux__
#include <sys/inotify.h>
#define LINUX_INOTIFY
#endif
#ifndef __GLIBC__
#include <sys/types.h>
#endif
#endif
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/statvfs.h>
#ifdef __APPLE__
#include <sys/attr.h>
#include <sys/ioctl.h>
#include <mach-o/dyld.h>
#include <sys/mman.h>
#include <ImageIO/ImageIO.h>
#include <dispatch/dispatch.h>
#endif
#if defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__APPLE__) || defined(__DragonFly__)
#include <sys/types.h>
#include <sys/event.h>
#include <sys/time.h>
#define BSD_KQUEUE
#elif defined(__HAIKU__)
#include "../misc/haiku/haiku_interop.h"
#define HAIKU_NM
#else
#include <sys/sysmacros.h>
#endif
#include <sys/wait.h>

#ifdef __linux__ /* Fix failure due to mvaddnwstr() */
#ifndef NCURSES_WIDECHAR
#define NCURSES_WIDECHAR 1
#endif
#elif defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) \
	|| defined(__APPLE__) || defined(__sun) || defined(__DragonFly__)
#ifndef _XOPEN_SOURCE_EXTENDED
#define _XOPEN_SOURCE_EXTENDED
#endif
#endif
#ifndef __USE_XOPEN /* Fix wcswidth() failure, ncursesw/curses.h includes whcar.h on Ubuntu 14.04 */
#define __USE_XOPEN
#endif
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <limits.h>
#ifndef NOLC
#include <langinfo.h>
#include <locale.h>
#endif
#include <pthread.h>
#include <stdio.h>
#ifndef NORL
#include <readline/history.h>
#include <readline/readline.h>
#endif
#ifdef PCRE2
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#else
#include <regex.h>
#endif
#include <signal.h>
#include <spawn.h>
#include <poll.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <stddef.h>
#include <ctype.h>
#include <wctype.h>
#include <stdalign.h>
#include <stdbool.h>
#ifndef __USE_XOPEN_EXTENDED
#define __USE_XOPEN_EXTENDED 1
#endif
#include <ftw.h>
#include <pwd.h>
#include <grp.h>

#ifdef MACOS_BELOW_1012
#include "../misc/macos-legacy/mach_gettime.h"
#endif

#if !defined(alloca) && defined(__GNUC__)
/*
 * GCC doesn't expand alloca() to __builtin_alloca() in standards mode
 * (-std=...) and not all standard libraries do or supply it, e.g.
 * NetBSD/arm64 so explicitly use the builtin.
 */
#define alloca(size) __builtin_alloca(size)
#endif

#include "nnn.h"
#include "dbg.h"

#if defined(ICONS_IN_TERM) || defined(NERD) || defined(EMOJI)
#define ICONS_ENABLED
#include ICONS_INCLUDE
#include "icons-hash.c"
#include "icons.h"
#endif

#if defined(ICONS_ENABLED) && defined(__APPLE__)
/*
 * For some reason, wcswidth returns 2 for certain icons on macOS
 * leading to duplicated first characters in filenames when navigating.
 * https://github.com/jarun/nnn/issues/1692
 * There might be a better way to fix it without requiring a refresh.
 */
#define macos_icons_hack() do { clrtoeol(); refresh(); } while(0)
#else
#define macos_icons_hack()
#endif

#ifdef TOURBIN_QSORT
#include "qsort.h"
#endif

/* Macro definitions */
#define VERSION      "5.3-amazebb"
#define GENERAL_INFO "BSD 2-Clause\nFork: https://github.com/amazebb/nnn\nUpstream: https://github.com/jarun/nnn"

#ifndef NOSSN
#define SESSIONS_VERSION 1
#endif

#ifndef S_BLKSIZE
#define S_BLKSIZE 512 /* S_BLKSIZE is missing on Android NDK (Termux) */
#endif

/*
 * NAME_MAX and PATH_MAX may not exist, e.g. with dirent.c_name being a
 * flexible array on Illumos. Use somewhat accommodating fallback values.
 */
#ifndef NAME_MAX
#define NAME_MAX 255
#endif

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

#define _ABSSUB(N, M)   (((N) <= (M)) ? ((M) - (N)) : ((N) - (M)))
#define ELEMENTS(x)     (sizeof(x) / sizeof(*(x)))
#undef MIN
#define MIN(x, y)       ((x) < (y) ? (x) : (y))
#undef MAX
#define MAX(x, y)       ((x) > (y) ? (x) : (y))
#define ISODD(x)        ((x) & 1)
#define ISBLANK(x)      ((x) == ' ' || (x) == '\t')
#define ISSPACE(x)      (ISBLANK(x) || (x) == '\n' || (x) == '\r' || (x) == '\f' || (x) == '\v')
#define TOUPPER(ch)     (((ch) >= 'a' && (ch) <= 'z') ? ((ch) - 'a' + 'A') : (ch))
#define TOLOWER(ch)     (((ch) >= 'A' && (ch) <= 'Z') ? ((ch) - 'A' + 'a') : (ch))
#define ISUPPER_(ch)    ((ch) >= 'A' && (ch) <= 'Z')
#define ISLOWER_(ch)    ((ch) >= 'a' && (ch) <= 'z')
#define CMD_LEN_MAX     (PATH_MAX + ((NAME_MAX + 1) << 1))
#define ALIGN_UP(x, A)  ((((x) + (A) - 1) / (A)) * (A))
#define READLINE_MAX    256UL
#define FILTER          '/'
#define RFILTER         '\\'
#define CASE            ':'
#define MSGWAIT         '$'
#define SYNC_BEGIN      "\033[?2026h" /* The terminal shows nothing until SYNC_END (ignored if unknown) */
#define SYNC_END        "\033[?2026l"
#define PLUG_POPUP_DELAY 500 /* ms to type a plugin key before the popup opens */
#define MSGDONE         (KEY_MAX + 1) /* A display toggle's message timed out: redraw, keep the entries */

/* Terminal focus reports (DEC mode 1004), asked for only while the main view waits for a key */
#define KEY_FOCUS_GAINED (KEY_MAX + 1000) /* Clear of the codes ncurses gives terminfo keys */
#define KEY_FOCUS_LOST   (KEY_MAX + 1001)
#define FOCUS_REPORT_ON  "\033[?1004h"
#define FOCUS_REPORT_OFF "\033[?1004l"
#define SELECT          ' '
#ifdef NERD
#define PROMPT_MARK     " \xe2\x9d\xaf " /* U+276F */
#else
#define PROMPT_MARK     "> "
#endif
#undef NEWLINE
#define NEWLINE         "\n"
#define NEWLINE_CHAR    '\n'
#define NUL_CHAR        '\0'
#define REGEX_MAX       48
#define ENTRY_INCR      64 /* Number of dir 'entry' structures to allocate per shot */
#define ENTRY_INCR_DU   1024 /* Larger increment in du mode to reduce realloc and wait-for-threads */
#define TASK_CAP_DU     256  /* Initial number of tasks for disk usage */
#define NAMEBUF_INCR    0x800 /* 64 dir entries at once, avg. 32 chars per file name = 64*32B = 2KB */
#define DESCRIPTOR_LEN  32
#define _ALIGNMENT      0x10 /* 16-byte alignment */
#define _ALIGNMENT_MASK 0xF
#define TMP_LEN_MAX     64
#define DOT_FILTER_LEN  7
#define ASCII_MAX       128
#define EXEC_ARGS_MAX   10
#define LIST_FILES_MAX  (1 << 14) /* Support listing 16K files */
#define LIST_INPUT_MAX  ((size_t)LIST_FILES_MAX * PATH_MAX)
#define SCROLLOFF       3 /* Leave top 2 lines */
#define ONSCREEN        (xlines - 4) /* Leave top 2 and bottom 2 lines */
#define COLOR_256       256
#define CREATE_NEW_KEY  (-1)
#define SIZE_8KB        (8 * 1024) /* 8 KB in bytes */
#define SIZE_16MB       (16 * 1024 * 1024) /* 16 MB in bytes */
#define RM_RECONFIRM    (10) /* Reconfirm rm on deleting more than these number of files */

/* Time intervals */
#define DBLCLK_INTERVAL_NS (400000000)
#define XDELAY_INTERVAL_MS (350000) /* 350 ms delay */

/* Use 8 contexts */
#define CTX_MAX 8
#define CTX_INVALID 0b111

#ifndef SED
/* BSDs or Solaris or SunOS */
#if defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__APPLE__) || defined(sun) || defined(__sun) || defined(__DragonFly__)
#define SED "gsed"
#else
#define SED "sed"
#endif
#endif

/* Large selection threshold */
#ifndef LARGESEL
#define LARGESEL 1000
#endif

#define MIN_DISPLAY_COL (CTX_MAX * 2) /* Narrowest screen drawn */
/* Detail-mode timestamp widths (must match print_time / print_time_compact) */
#define TIME_COLS_ISO     16 /* YYYY-MM-DD HH:MM */
#define TIME_COLS_COMPACT 12 /* "DD MMM HH:MM" or "MMM DD HH:MM" */
#define TIME_COLS_ISO_DAY     10 /* YYYY-MM-DD (no clock) */
/* Detail prefix besides timestamp: leading space + perms(5) + size(9) + trailing space */
#define COL_GAP           1  /* spaces between detail columns */
#define PERM_COLS         3  /* octal digits */
#define ARCHIVE_CMD_LEN 16
#define BLK_SHIFT_512   9

/* Detect hardlinks in du */
#define HASH_BITS   (0xFFFFFF)
#define HASH_OCTETS (HASH_BITS >> 6) /* 2^6 = 64 */

/* Entry flags */
#define DIR_OR_DIRLNK 0x01
#define HARD_LINK     0x02
#define SYM_ORPHAN    0x04
#define FILE_MISSING  0x08
#define FILE_SELECTED 0x10
#define FILE_SCANNED  0x20
#define FILE_YOUNG    0x40
#define FILE_IGNORED  0x80 /* git ignored; drawn dim unless NNN_GITIGNORE=mark */

#define IS_DIR_OR_DIRLNK(ent) (((ent)->flags & DIR_OR_DIRLNK) != 0)

/* Macros to define process spawn behaviour as flags */
#define F_NONE    0x00  /* no flag set */
#define F_MULTI   0x01  /* first arg can be combination of args; to be used with F_NORMAL */
#define F_NOWAIT  0x02  /* don't wait for child process (e.g. file manager) */
#define F_NOTRACE 0x04  /* suppress stdout and stderr (no traces) */
#define F_NORMAL  0x08  /* spawn child process in non-curses regular CLI mode */
#define F_CONFIRM 0x10  /* run command - show results before exit (must have F_NORMAL) */
#define F_CHKRTN  0x20  /* wait for user prompt if cmd returns failure status */
#define F_NOSTDIN 0x40  /* suppress stdin */
#define F_PAGE    0x80  /* page output in run-cmd-as-plugin mode */
#define F_TTY     0x100 /* Force stdout to go to tty if redirected to a non-tty */
#define F_WINDOW  0x200 /* Show the contents in a floating window */
#define F_CLI     (F_NORMAL | F_MULTI)
#define F_SILENT  (F_CLI | F_NOTRACE)
#define F_QUIET   (F_NOTRACE | F_NOSTDIN) /* No output, curses stays up */

/* Version compare macros */
/*
 * states: S_N: normal, S_I: comparing integral part, S_F: comparing
 *         fractional parts, S_Z: idem but with leading Zeroes only
 */
#define S_N 0x0
#define S_I 0x3
#define S_F 0x6
#define S_Z 0x9

/* result_type: VCMP: return diff; VLEN: compare using len_diff/diff */
#define VCMP 2
#define VLEN 3

/* Command history */
#define MAX_HISTORY 0xF0 /* Must stay below INVALID_POS */
#define HIST_TAIL   0x10000 /* Bytes read from the end of the zsh history */
#define INVALID_POS 0xFF

/* Volume info */
#define VFS_AVAIL 0
#define VFS_USED  1
#define VFS_SIZE  2

/* Git icons */
#ifdef NERD
/* Octicons diff icons (3 bytes each, so they fit the 4 byte status copy) */
#define GIT_ADD "\uf457"
#define GIT_DEL "\uf458"
#define GIT_IGN "\uf474"
#define GIT_MOD "\uf459"
#define GIT_NEW "?"
#define GIT_NON " "
#define GIT_UPD "\uf419"
#else
#define GIT_ADD "A"
#define GIT_DEL "D"
#define GIT_IGN "!"
#define GIT_MOD "M"
#define GIT_NEW "?"
#define GIT_NON "-"
#define GIT_UPD "U"
#endif

/* TYPE DEFINITIONS */
typedef unsigned int uint_t;
typedef unsigned char uchar_t;
typedef unsigned short ushort_t;
typedef unsigned long long ullong_t;

/* STRUCTURES */

/* Directory entry */
typedef struct entry {
	char *name;  /* 8 bytes */
	time_t sec;  /* 8 bytes */
	uint_t nsec; /* 4 bytes (enough to store nanosec) */
	mode_t mode; /* 4 bytes */
	off_t size;  /* 8 bytes */
	struct {
		ullong_t blocks : 39; /* enough for 256 TiB in 512B blocks allocated */
		ullong_t dusz   : 1;  /* size holds a disk usage calculated by D */
		ullong_t nlen   : 16; /* 2 bytes (length of file name) */
		ullong_t flags  : 8;  /* 1 byte (flags specific to the file) */
	};
#ifndef NOUG
	uid_t uid; /* 4 bytes */
	gid_t gid; /* 4 bytes */
#endif
	char git_status[2][5];
} *pEntry;

/* Selection marker */
typedef struct {
	char *startpos;
	size_t len;
} selmark;

/* Key-value pairs from env */
typedef struct {
	int key;
	int off;
} kv;

typedef struct {
#ifdef PCRE2
	const pcre2_code *pcre2x;
#else
	const regex_t *regex;
#endif
	const char *str;
} fltrexp_t;

/*
 * Settings
 */
typedef struct {
	uint_t filtermode : 1;  /* Set to enter filter mode */
	uint_t timeorder  : 1;  /* Set to sort by time */
	uint_t sizeorder  : 1;  /* Set to sort by file size */
	uint_t apparentsz : 1;  /* Set to sort by apparent size (disk usage) */
	uint_t blkorder   : 1;  /* Set to sort by blocks used (disk usage) */
	uint_t extnorder  : 1;  /* Order by extension */
	uint_t showhidden : 1;  /* Set to show hidden files */
	uint_t preview    : 1;  /* Show preview pane */
	uint_t showdetail : 1;  /* Clear to show lesser file info */
	uint_t ctxactive  : 1;  /* Context active or not */
	uint_t reverse    : 1;  /* Reverse sort */
	uint_t version    : 1;  /* Version sort */
	uint_t compacttime : 1; /* compact timestamps (-y / -Y) */
	/* The following settings are global */
	uint_t curctx     : 3;  /* Current context number */
	uint_t prefersel  : 1;  /* Prefer selection over current, if exists */
	uint_t fileinfo   : 1;  /* Show file information on hover */
	uint_t nonavopen  : 1;  /* Open file on right arrow or `l` */
	uint_t autoenter  : 1;  /* auto-enter dir in type-to-nav mode */
	uint_t ustime     : 1;  /* Month first: MMM DD */
	uint_t todaytime  : 1;  /* Print weekday and time for entries modified today (-Z) */
	uint_t useeditor  : 1;  /* Use VISUAL to open text files */
	uint_t nodirsize  : 1;  /* Hide directory sizes in detail mode */
	uint_t nosize     : 1;  /* With nodirsize: hide file sizes too (I cycles all, files only, none) */
	uint_t hidedusz   : 1;  /* I hides sizes calculated by D too; D clears it */
	uint_t noperms    : 1;  /* Hide octal permissions in detail mode */
	uint_t fuzzy      : 1;  /* Use fuzzy filters */
	uint_t regex      : 1;  /* Use regex filters */
	uint_t x11        : 1;  /* Copy to system clipboard, show notis, xterm title */
	uint_t timetype   : 2;  /* Time sort type (0: access, 1: change, 2: modification, 3: added) */
	uint_t prevtime   : 2;  /* Time type to restore on leaving an NNN_ORDER directory */
	uint_t cliopener  : 1;  /* All-CLI app opener */
	uint_t waitedit   : 1;  /* For ops that can't be detached, used EDITOR */
	uint_t rollover   : 1;  /* Roll over at edges */
	uint_t normalgit  : 1;  /* Show git status in normal mode */
	uint_t noclock    : 1;  /* Hide HH:MM in the timestamp column (-k) */
	uint_t notime     : 1;  /* Hide the timestamp column (y) */
	uint_t typeview   : 2;  /* Listed types, TYPE_* (F) */
	uint_t gitonly    : 1;  /* With normalgit: list only entries git tracks (i) */
} settings;

/* Non-persistent program-internal states (alphabeical order) */
typedef struct {
	uint_t autofifo   : 1;  /* Auto-create NNN_FIFO */
	uint_t autonext   : 1;  /* Auto-advance on file open */
	uint_t dirctx     : 1;  /* Show dirs in context color */
	uint_t duinit     : 1;  /* Initialize disk usage */
	uint_t fifomode   : 1;  /* FIFO notify mode: 0: preview, 1: explorer */
	uint_t forcequit  : 1;  /* Do not prompt on quit */
	uint_t initfile   : 1;  /* Positional arg is a file */
	uint_t interrupt  : 1;  /* Program received an interrupt */
	uint_t move       : 1;  /* Move operation */
	uint_t oldcolor   : 1;  /* Use older colorscheme */
	uint_t picked     : 1;  /* Plugin has picked files */
	uint_t picker     : 1;  /* Write selection to user-specified file */
	uint_t pluginit   : 1;  /* Plugin framework initialized */
	uint_t prstssn    : 1;  /* Persistent session */
	uint_t rangesel   : 1;  /* Range selection on */
	uint_t selbm      : 1;  /* Select a bookmark from bookmarks directory */
	uint_t selmode    : 1;  /* Set when selecting files */
	uint_t stayonsel  : 1;  /* Disable auto-advance on selection */
	uint_t uidgid     : 1;  /* Show owner and group info */
	uint_t usebsdtar  : 1;  /* Use bsdtar as default archive utility */
	uint_t xprompt    : 1;  /* Use native prompt instead of readline prompt */
	uint_t showlines  : 1;  /* Show line numbers */
	uint_t plugparsed : 1;  /* Plugin kv pairs parsed */
	uint_t lastctx    : 3;  /* Last context number visited */
	uint_t reserved   : 1;  /* Adjust when adding/removing a field */
	uint_t closedctx  : 3;  /* Last closed context number */
} runstate;

/* Contexts or workspaces */
typedef struct {
	char c_path[PATH_MAX];     /* Current dir */
	char c_last[PATH_MAX];     /* Last visited dir */
	char c_name[NAME_MAX + 1]; /* Current file name */
	char c_fltr[REGEX_MAX];    /* Current filter */
	settings c_cfg;            /* Current configuration */
	uint_t color;              /* Color code for directories */
} context;

#ifndef NOSSN
typedef struct {
	size_t ver;
	size_t pathln[CTX_MAX];
	size_t lastln[CTX_MAX];
	size_t nameln[CTX_MAX];
	size_t fltrln[CTX_MAX];
} session_header_t;
#endif

typedef struct {
	char status[2];
	char path[PATH_MAX];
} git_status_t;

/* GLOBALS */
struct {
	bool show;
	size_t len;
	git_status_t *statuses;
} git_statuses;
static const char *gitstat_notice;
static ushort_t archiveflags = F_CLI | F_CONFIRM; /* NNN_ARCHIVELIST=0: no file list, run silently */

/* Configuration, contexts */
static settings cfg = {
	.ctxactive = 1,
	.autoenter = 1,
	.timetype = 2, /* T_MOD */
	.rollover = 1,
};

alignas(max_align_t) static context g_ctx[CTX_MAX];

/* Column after each context on the top line, 0 if not drawn; set by redraw() for mouse clicks */
static int ctxend[CTX_MAX];

static int ndents, cur, last, curscroll, last_curscroll, total_dents = ENTRY_INCR;
static int nselected;
#ifndef NOFIFO
static int fifofd = -1;
#endif
static int devnullfd = -1;
static int fitcount = -1; /* Entries set_fitcols() measured; -1: measure again */
static time_t gtimesecs;
static struct tm gtoday; /* Date of gtimesecs, for the compact time styles */
static uint_t idletimeout, selbufpos, selbuflen;
static ushort_t xlines, xcols;

#ifdef NERD
/* Rounded Powerline caps for the cursor highlight; NNN_PILL=0 disables them */
#define PILL_L "\xee\x82\xb6" /* U+E0B6 */
#define PILL_R "\xee\x82\xb4" /* U+E0B4 */
static bool pill = TRUE;
#else
#define PILL_L ""
#define PILL_R ""
#define pill FALSE
#endif
#define STATUS_DEFAULT       "ftspon"
static char statusorder[8] = STATUS_DEFAULT; /* NNN_STATUS: detail segments, left to right = drop priority */

static bool msgcolor; /* Message pill color pair is set up (256 colors) */

/* Git segment pairs, above the icon pairs (<= 245): cap into the segment, text, closing cap; clean (green) / changed (red) */
#define C_GIT 246 /* + 3 * changed: +0 cap in (set per redraw), +1 text, +2 cap out */
static bool gitpairs, gitrgb;
static char gitbranch[128];
/* Top line mark while only tracked entries are listed */
#ifdef NERD
#define GITONLY_MARK    " \xef\x82\xb0" /* U+F0B0 funnel */
#define GITONLY_COLS    2
#define FILTER_MARK     "\xef\x82\xb0 " /* Footer, before the applied filter */
#else
#define GITONLY_MARK    " [tracked]"
#define GITONLY_COLS    10
#define FILTER_MARK     "/"
#endif
static bool hidestatus; /* H: leave the status line blank */
static bool gittrack; /* Folder is tracked by the bare ~/.dotfiles repo */
static char sshid[384]; /* "user@host" before the top line path in an ssh session; NNN_SSHID=0 disables */
#define C_SSH (C_GIT + 6) /* +0 text (white on purple), +1 cap out (set per redraw), +2 cap in; NNN_SSHCOLOR sets the purple */
#define C_CTX (C_SSH + 3) /* Grey pill of the other contexts in use; the last pair COLOR_PAIR() holds */
static bool sshpairs;
static int sshbg = 98;

/* Dim git ignored entries (default); NNN_GITIGNORE=mark marks them !! in the git column instead */
static bool gitdim = TRUE;

/* How timestamps of recently modified ("young") entries stand out; NNN_YOUNG selects */
#define YOUNG_REVERSE   0 /* reverse video (as upstream) */
#define YOUNG_PILL      1 /* reverse video with rounded caps (needs pill support) */
#define YOUNG_NONE      2
#define YOUNG_ICON      3 /* clock icon in the spare cell before the time (needs O_NERD) */
#define CLOCK_ICON "\xef\x80\x97" /* U+F017 nf-fa-clock_o */
#ifdef NERD
static uchar_t youngstyle = YOUNG_ICON;
#else
static uchar_t youngstyle = YOUNG_REVERSE;
#endif

#define PILL_EXTRA 3 /* Columns a pill takes besides its text: two caps and the gap */

/* Terminal.app before macOS 26 brightens coloured text on the default background, so the pill
 * caps (glyphs) differ from the pill body (a background). Colour 256 is not "default" to it:
 * pairs drawn on the default background use colour 255 instead, and setab sends 255 as 256. */
#ifdef NERD
static bool at256;
static void at256_setup(void);
#else
#define at256 FALSE
#define at256_setup() ((void)0)
#endif

static int pair_init(short pair, short fg, short bg)
{
	return init_pair(pair, fg, (bg < 0 && at256) ? 255 : bg);
}

/* Pill: cap, reversed text with no padding, cap, gap */
static void pill_open(void)
{
	addstr(PILL_L);
	attron(A_REVERSE);
}

static void pill_close(void)
{
	attroff(A_REVERSE);
	addstr(PILL_R);
	addch(' ');
}

/* The same in a color pair; 0 keeps the current one */
static void pill_open_pair(int pair)
{
	attron(COLOR_PAIR(pair));
	pill_open();
}

static void pill_close_pair(int pair)
{
	pill_close();
	attroff(COLOR_PAIR(pair));
}
static ushort_t idle;
static uchar_t maxbm, maxplug, maxorder;
static uchar_t cfgsort[CTX_MAX + 1];
static uchar_t selcmdpos = INVALID_POS, lastcmdpos = INVALID_POS;
static char *cmd_hist[MAX_HISTORY] = {0};
static char *bmstr;
static char *pluginstr;
static char *orderstr;
static char *opener;
static char *editor;
static char *enveditor;
static char *pager;
static char *shell;
static char shprompt[NAME_MAX + 8]; /* Command prompt (]): the shell name and a mark */
static char *home;
static char *initpath;
static char *cfgpath;
static char *selpath;
static char *listpath;
static char *listroot;
static char *plgpath;
static char *pnamebuf, *pselbuf, *findselpos;
static char *mark;
static char *trashcmd;
static char *previewer = NULL;
#ifndef NOX11
static char hostname[_POSIX_HOST_NAME_MAX + 1];
#endif
#ifndef NOFIFO
static char *fifopath;
#endif
static char *env_optbuf; /* Backing storage for NNN_OPTS tokens */
static ullong_t *ihashbmp;
static ullong_t *dir_dispatched_bmp; /* dir inodes already dispatched (avoid double-count same subtree) */
static struct entry *pdents;
static blkcnt_t dir_blocks;
static kv *bookmark;
static kv *plug;
static kv *order;
static ushort_t homelen;
static uchar_t tmpfplen;
static uchar_t blk_shift = BLK_SHIFT_512;
#ifndef NOMOUSE
#if NCURSES_MOUSE_VERSION > 1
static int scroll_lines=1;
#endif
static int middle_click_key;
#endif
#ifdef PCRE2
static pcre2_code *archive_pcre2;
#else
static regex_t archive_re;
#endif
#ifndef NOSSN
static char curssn[NAME_MAX + 1];
#endif

/* pthread related */
#define NUM_DU_THREADS_MAX 32

static int num_du_threads;  /* Set from sysconf(_SC_NPROCESSORS_ONLN), 2..NUM_DU_THREADS_MAX */
static volatile int active_threads;
static pthread_mutex_t running_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t du_count_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t du_cond = PTHREAD_COND_INITIALIZER;
static pthread_cond_t work_cond = PTHREAD_COND_INITIALIZER;
static volatile bool work_ready[NUM_DU_THREADS_MAX];
static volatile bool du_shutdown;
static pthread_t worker_tids[NUM_DU_THREADS_MAX];
#if !defined(__GNUC__) && !defined(__clang__)
static pthread_mutex_t hardlink_mutex = PTHREAD_MUTEX_INITIALIZER;
#endif
static bool first_call;
static ullong_t *core_files;
static blkcnt_t *core_blocks;
static ullong_t num_files;

typedef struct {
	blkcnt_t blocks;
	ullong_t files;
	size_t pending;
	int entnum;
	bool mntpoint;
	bool no_aggregate;
} du_group;

typedef struct {
	char *path;
	du_group *group;
	bool count_root;
} du_task;

static du_task *du_tasks;
static size_t du_task_len;
static size_t du_task_cap;
static size_t du_tasks_pending;

typedef struct {
	char path[PATH_MAX];
	int entnum;
	ushort_t core;
	bool mntpoint;
	bool no_aggregate; /* same dir seen twice (e.g. symlink); fill pdents only, don't add to totals */
} thread_data;

static thread_data *core_data;

/* Retain old signal handlers */
static struct sigaction oldsighup;
static struct sigaction oldsigtstp;
static struct sigaction oldsigwinch;

/* For use in functions which are isolated and don't return the buffer */
alignas(max_align_t) static char g_buf[CMD_LEN_MAX];

/* For use as a scratch buffer in selection manipulation */
alignas(max_align_t) static char g_sel[PATH_MAX];

/* Buffer to store tmp file path to show selection, file stats and help */
alignas(max_align_t) static char g_tmpfpath[TMP_LEN_MAX];

/* Buffer to store plugins control pipe location */
alignas(max_align_t) static char g_pipepath[TMP_LEN_MAX];

/* Non-persistent runtime states */
static runstate g_state = {.lastctx = CTX_INVALID, .closedctx = CTX_INVALID};

/* Options to identify file MIME */
#ifdef __APPLE__
#define FILE_MIME_OPTS "-bIL"
#elif !defined(__sun) /* no MIME option for 'file' */
#define FILE_MIME_OPTS "-biL"
#endif

/* Macros for utilities */
#define UTIL_OPENER    0
#define UTIL_ATOOL     1
#define UTIL_BSDTAR    2
#define UTIL_UNZIP     3
#define UTIL_TAR       4
#define UTIL_LOCKER    5
#define UTIL_LAUNCH    6
#define UTIL_SH_EXEC   7
#define UTIL_BASH      8
#define UTIL_SSHFS     9
#define UTIL_RCLONE    10
#define UTIL_VI        11
#define UTIL_LESS      12
#define UTIL_SH        13
#define UTIL_FZF       14
#define UTIL_NTFY      15
#define UTIL_CBCP      16
#define UTIL_NMV       17
#define UTIL_TRASH_CLI 18
#define UTIL_GIO_TRASH 19
#define UTIL_RM_RF     20
#define UTIL_ARCHMNT   21
#define UTIL_NPREVIEW  22

/* Utilities to open files, run actions */
static char * const utils[] = {
#ifdef __APPLE__
	"/usr/bin/open",
#elif defined __CYGWIN__
	"cygstart",
#elif defined __HAIKU__
	"open",
#else
	"xdg-open",
#endif
	"atool",
	"bsdtar",
	"unzip",
	"tar",
#ifdef __APPLE__
	"bashlock",
#elif defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__DragonFly__)
	"lock",
#elif defined __HAIKU__
	"peaclock",
#else
	"vlock",
#endif
	"launch",
	"sh -c",
	"bash",
	"sshfs",
	"rclone",
	"vi",
	"less",
	"sh",
	"fzf",
	".ntfy",
	".cbcp",
	".nmv",
	"trash-put",
	"gio trash",
	"rm -rf --",
	"archivemount",
	".npreview",
};

/* Common strings */
#define MSG_ZERO         0 /* Unused */
#define MSG_0_ENTRIES    1
#define STR_TMPFILE      2
#define MSG_0_SELECTED   3
#define MSG_CANCEL       4
#define MSG_FAILED       5
#define MSG_SSN_NAME     6
#define MSG_CP_MV_AS     7
#define MSG_CUR_SEL_OPTS 8
#define MSG_FILE_LIMIT   9
#define MSG_SIZE_LIMIT   10
#define MSG_NEW_OPTS     11
#define MSG_CLI_MODE     12
#define MSG_OVERWRITE    13
#define MSG_SSN_OPTS     14
#define MSG_QUIT_ALL     15
#define MSG_HOSTNAME     16
#define MSG_ARCHIVE_NAME 17
#define MSG_OPEN_WITH    18
#define MSG_NEW_PATH     19
#define MSG_LINK_PREFIX  20
#define MSG_COPY_NAME    21
#define MSG_ENTER        22
#define MSG_SEL_MISSING  23
#define MSG_ACCESS       24
#define MSG_EMPTY_FILE   25
#define MSG_UNSUPPORTED  26
#define MSG_NOT_SET      27
#define MSG_EXISTS       28
#define MSG_FEW_COLUMNS  29
#define MSG_REMOTE_OPTS  30
#define MSG_RCLONE_DELAY 31
#define MSG_APP_NAME     32
#define MSG_ARCHIVE_OPTS 33
#define MSG_KEYS         34
#define MSG_INVALID_REG  35
#define MSG_ORDER        36
#define MSG_LAZY         37
#define MSG_FIRST        38
#define MSG_RM_TMP       39
#define MSG_INVALID_KEY  40
#define MSG_SILENT       0xff /* Not a message: a prompt was cancelled */
#define MSG_NOCHANGE     41
#define MSG_DIR_CHANGED  42
#define MSG_BM_NAME      43
#define MSG_ARCHIVE_RLTV 44
#define MSG_NOT_FOUND    45
#define MSG_CUR_SEL_S    46
#define MSG_NO_GITROOT   47
#define MSG_ALL_SEL      48

static const char * const messages[] = {
	"",
	"0 entries",
	"/.nnnXXXXXX",
	"0 selected",
	"cancelled",
	"failed!",
	"Session name: ",
	"'c'p/'m'v as?",
	"'c'urrent/'s'el?",
	"file limit exceeded",
	"size limit exceeded",
	"['f'ile]/'d'ir/'s'ym/'h'ard?",
	"['g'ui]/'c'li?",
	"Overwrite? [y/n]",
	"'s'ave/'l'oad/'r'estore?",
	"Quit all contexts? [y/n]",
	"Remote name (- for hovered): ",
	"Save archive as: ",
	"Open with: ",
	"[Path/]name: ",
	"Link prefix [@ for none]: ",
	"Copy [path/]name: ",
	"\n'Enter' to continue",
	"open failed",
	"dir inaccessible",
	"empty! edit/open with",
	"?",
	"not set",
	"entry exists",
	"too few cols!",
	"'s'shfs/'r'clone?",
	"refresh if slow",
	"App: ",
	"['l's]/'o'pen/e'x'tract/'m'nt?",
	"Keys:",
	"invalid regex",
	"'a'pparent/'d'isk/'e'xt/'s'ize/'t'ime/'v'er/'n'ame?",
	"Unmount failed! Try lazy? [y/n]",
	"First file (\')/char?",
	"Remove tmp file? [y/n]",
	"Invalid Key",
	"unchanged",
	"dir changed, range sel off",
	"Name: ",
	"Add files with relative path? [y/n]",
	"command not found",
	"'c'urrent/['s'el]?",
	"not in a git repo",
	"'a'll/['s'el]?",
};

/* Supported configuration environment variables */
#define NNN_OPTS    0
#define NNN_BMS     1
#define NNN_PLUG    2
#define NNN_OPENER  3
#define NNN_COLORS  4
#define NNN_FCOLORS 5
#define NNNLVL      6
#define NNN_PIPE    7
#define NNN_MCLICK  8
#define NNN_SEL     9
#define NNN_ARCHIVE 10
#define NNN_ORDER   11
#define NNN_HELP    12
#define NNN_TRASH   13

static const char * const env_cfg[] = {
	"NNN_OPTS",
	"NNN_BMS",
	"NNN_PLUG",
	"NNN_OPENER",
	"NNN_COLORS",
	"NNN_FCOLORS",
	"NNNLVL",
	"NNN_PIPE",
	"NNN_MCLICK",
	"NNN_SEL",
	"NNN_ARCHIVE",
	"NNN_ORDER",
	"NNN_HELP",
	"NNN_TRASH",
};

/* Required environment variables */
#define ENV_SHELL  0
#define ENV_VISUAL 1
#define ENV_EDITOR 2
#define ENV_PAGER  3
#define ENV_NCUR   4

static const char * const envs[] = {
	"SHELL",
	"VISUAL",
	"EDITOR",
	"PAGER",
	"nnn",
};

/* Time type used */
#define T_ACCESS 0
#define T_CHANGE 1
#define T_MOD    2
#define T_ADDED  3 /* macOS Finder's Date Added */

/* Keys of the time types, in the order of their values */
#ifdef __APPLE__
#define TIME_KEYS "acmd"
#else
#define TIME_KEYS "acm"
#endif

/* Platform-agnostic nanosecond timestamp accessors */
#ifdef __APPLE__
#define NSEC_MTIME(sb) ((uint_t)(sb).st_mtimespec.tv_nsec)
#define NSEC_ATIME(sb) ((uint_t)(sb).st_atimespec.tv_nsec)
#define NSEC_CTIME(sb) ((uint_t)(sb).st_ctimespec.tv_nsec)
#else
#define NSEC_MTIME(sb) ((uint_t)(sb).st_mtim.tv_nsec)
#define NSEC_ATIME(sb) ((uint_t)(sb).st_atim.tv_nsec)
#define NSEC_CTIME(sb) ((uint_t)(sb).st_ctim.tv_nsec)
#endif

#define PROGRESS_CP   "cpg -giRp --"
#define PROGRESS_MV   "mvg -gi --"
static char cp[sizeof PROGRESS_CP] = "cp -iRp --";
static char mv[sizeof PROGRESS_MV] = "mv -i --";

/* Archive commands */
static char * const archive_cmd[] = {"atool -a", "bsdtar -acvf", "zip -r", "tar -acvf"};

/* Tokens used for path creation */
#define TOK_BM  0
#define TOK_SSN 1
#define TOK_MNT 2
#define TOK_PLG 3

static const char * const toks[] = {
	"bookmarks",
	"sessions",
	"mounts",
	"plugins", /* must be the last entry */
};

/* Patterns */
#define P_CPMVFMT 0
#define P_CPMVRNM 1
#define P_ARCHIVE 2
#define P_ARCHIVE_CMD 3

static const char * const patterns[] = {
	SED" -i 's|^\\(\\(.*/\\)\\(.*\\)$\\)|#\\1\\n\\3|' '%s'",
	SED" 's|^\\([^#/][^/]\\?.*\\)$|%s/\\1|;s|^#\\(/.*\\)$|\\1|' "
		"'%s' | tr '\\n' '\\0' | xargs -0 -n2 sh -c '%s \"$0\" \"$@\" < /dev/tty'",
	"\\.(bz|bz2|gz|tar|taz|tbz|tbz2|tgz|tzst|z|zip|zst)$", /* Basic formats that don't need external tools */
	"xargs -0 %s %s < %s",
};

/* Colors */
#define C_BLK (CTX_MAX + 1) /* Block device: DarkSeaGreen1 */
#define C_CHR (C_BLK + 1)   /* Character device: Yellow1 */
#define C_DIR (C_CHR + 1)   /* Directory: DeepSkyBlue1 */
#define C_EXE (C_DIR + 1)   /* Executable file: Green1 */
#define C_FIL (C_EXE + 1)   /* Regular file: Normal */
#define C_HRD (C_FIL + 1)   /* Hard link: Plum4 */
#define C_LNK (C_HRD + 1)   /* Symbolic link: Cyan1 */
#define C_MIS (C_LNK + 1)   /* Missing file OR file details: Grey62 */
#define C_ORP (C_MIS + 1)   /* Orphaned symlink: DeepPink1 */
#define C_PIP (C_ORP + 1)   /* Named pipe (FIFO): Orange1 */
#define C_SOC (C_PIP + 1)   /* Socket: MediumOrchid1 */
#define C_UND (C_SOC + 1)   /* Unknown OR 0B regular/exe file: Red1 */
#define C_TIM (C_UND + 1)   /* Detail time (falls back to C_MIS): Blue */
#define C_SIZ (C_TIM + 1)   /* Detail size (falls back to C_MIS): LightGoldenrod3 */
#define C_MSG (C_SIZ + 1)   /* Message pill, orange (NNN_MSGCOLOR); icon pairs start at +2, and COLOR_PAIR() only holds 0-255 */

static const char gcolors[] = "c1e2272e006033f7c6d6abc404b3";
static uint_t fcolors[C_SIZ + 1] = {0};

#ifdef ICONS_ENABLED
/* An icon colour's pair is C_SIZ + 1 + colour: it must stay below the git pairs */
#define COLOR_X(N, V) _Static_assert(C_SIZ + 1 + (V) < C_GIT, #N " collides with the git pairs");
COLOR_LIST
#undef COLOR_X
#endif

/* Event handling */
#ifdef LINUX_INOTIFY
#define NUM_EVENT_SLOTS 32 /* Make room for 32 events */
#define EVENT_SIZE (sizeof(struct inotify_event))
#define EVENT_BUF_LEN (EVENT_SIZE * NUM_EVENT_SLOTS)
static int inotify_fd, inotify_wd = -1;
static uint_t INOTIFY_MASK = /* IN_ATTRIB | */ IN_CREATE | IN_DELETE | IN_DELETE_SELF
			   | IN_MODIFY | IN_MOVE_SELF | IN_MOVED_FROM | IN_MOVED_TO;
#elif defined(BSD_KQUEUE)
#define NUM_EVENT_SLOTS 1
#define NUM_EVENT_FDS 1
static int kq, event_fd = -1;
static struct kevent events_to_monitor[NUM_EVENT_FDS];
static uint_t KQUEUE_FFLAGS = NOTE_DELETE | NOTE_EXTEND | NOTE_LINK
			    | NOTE_RENAME | NOTE_REVOKE | NOTE_WRITE;
static struct timespec gtimeout;
#elif defined(HAIKU_NM)
static bool haiku_nm_active = FALSE;
static haiku_nm_h haiku_hnd;
#endif

/* Function macros */
#define tolastln() move(xlines - 1, 0)
#define tocursor() move(cur + 2 - curscroll, 0)
#define exitcurses() (img_clear(), endwin())
static void img_clear(void);
#define istopdir(path) ((path)[1] == '\0' && (path)[0] == '/')
#define settimeout() timeout(1000)
#define cleartimeout() timeout(-1)
#define errexit() printerr(__LINE__)
#define setdirwatch() (cfg.filtermode ? (presel = FILTER) : (watch = TRUE))
#define filterset() (g_ctx[cfg.curctx].c_fltr[1])
/* We don't care about the return value from strcmp() */
#define xstrcmp(a, b) strcmp((a), (b))
/* A faster version of xisdigit */
#define xisdigit(c) ((unsigned int) (c) - '0' <= 9)
#define xerror() xerror_func(__LINE__)

#ifdef TOURBIN_QSORT
#define ENTLESS(i, j) (entrycmpfn(pdents + (i), pdents + (j)) < 0)
#define ENTSWAP(i, j) (swap_ent((i), (j)))
#define ENTSORT(pdents, ndents, entrycmpfn) QSORT((ndents), ENTLESS, ENTSWAP)
#else
#define ENTSORT(pdents, ndents, entrycmpfn) qsort((pdents), (ndents), sizeof(*(pdents)), (entrycmpfn))
#endif

#define xstrlen(s) strlen(s)

/* Function forward declarations */
static void redraw(char *path);
static int spawn(char *command, char *arg1, char *arg2, char *arg3, ushort_t flag);
static void move_cursor(int target, int ignore_scrolloff);
static char *load_input(int fd, const char *path);
static int set_sort_flags(int r);
static void statusbar(char *path);
static bool get_output(char *command, char *arg1, char *arg2, int fdout, bool page);
#ifndef NOFIFO
static void notify_fifo(bool force);
#endif
static inline bool selforparent(const char *path);
static void dirwalk(char *path, int entnum, bool mountpoint, bool no_aggregate);
static void spawn_sh_exec(char *cmd);
static void move_cursor_next(void);
static void term_write(const char *mode);
static void term_write_len(const char *buf, size_t len);

/* Functions */

static void sigint_handler(int sig)
{
	(void) sig;
	g_state.interrupt = 1;
}

static void clean_exit_sighandler(int sig)
{
	(void) sig;
	term_write(FOCUS_REPORT_OFF);
	exitcurses();
	/* This triggers cleanup() thanks to atexit() */
	exit(EXIT_SUCCESS);
}

static char *xitoa(uint_t val)
{
	static char dst[32];
	char *p = dst + 31;
	*p = '\0';
	do {
		*--p = '0' + (val % 10);
		val /= 10;
	} while (val);
	return p;
}

static void xerror_func(int line)
{
	perror(xitoa(line));
}

/* Return the integer value of a char representing HEX */
static uchar_t xchartohex(uchar_t c)
{
	if (xisdigit(c))
		return c - '0';

	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;

	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;

	return c;
}

/*
 * Source: https://elixir.bootlin.com/linux/latest/source/arch/alpha/include/asm/bitops.h
 * Optimized: atomic test-and-set per word so different inodes (different words) don't contend.
 */
static inline bool test_set_bit(uint_t nr)
{
	nr &= HASH_BITS;
	ullong_t *m = ihashbmp + (nr >> 6);
	ullong_t bit = 1ULL << (nr & 63);

#if defined(__GNUC__) || defined(__clang__)
	/* Relaxed ordering is sufficient: only need atomicity for this bitmap */
	ullong_t old = __atomic_fetch_or(m, bit, __ATOMIC_RELAXED);
	return (old & bit) == 0;
#else
	pthread_mutex_lock(&hardlink_mutex);
	if (*m & bit) {
		pthread_mutex_unlock(&hardlink_mutex);
		return FALSE;
	}
	*m |= bit;
	pthread_mutex_unlock(&hardlink_mutex);
	return TRUE;
#endif
}

/* Track directory (dev,ino) already dispatched; main-thread only, avoids double-counting same subtree */
static bool test_set_bit_dir(dev_t dev, ino_t ino)
{
	uint_t nr = (uint_t)((ullong_t)dev ^ (ullong_t)ino) & HASH_BITS;
	ullong_t *m = dir_dispatched_bmp + (nr >> 6);
	ullong_t bit = 1ULL << (nr & 63);

	if (*m & bit)
		return FALSE;
	*m |= bit;
	return TRUE;
}

#ifndef __APPLE__
/* Increase the limit on open file descriptors, if possible */
static void max_openfds(void)
{
	struct rlimit rl;

	if (!getrlimit(RLIMIT_NOFILE, &rl))
		if (rl.rlim_cur < rl.rlim_max) {
			rl.rlim_cur = rl.rlim_max;
			setrlimit(RLIMIT_NOFILE, &rl);
		}
}
#endif

/*
 * Wrapper to realloc()
 * Frees current memory if realloc() fails and returns NULL.
 *
 * The *alloc() family returns aligned address: https://man7.org/linux/man-pages/man3/malloc.3.html
 */
static void *xrealloc(void *pcur, size_t len)
{
	void *pmem = realloc(pcur, len);

	if (!pmem)
		free(pcur);

	return pmem;
}

/*
 * Just a safe strncpy(3)
 * Always null ('\0') terminates if both src and dest are valid pointers.
 * Returns the number of bytes copied including terminating null byte.
 */
static size_t xstrsncpy(char *restrict dst, const char *restrict src, size_t n)
{
	char *end = memccpy(dst, src, '\0', n);

	if (!end) {
		if (n)
			dst[n - 1] = '\0';
		end = dst + n; /* If we return n here, binary size increases due to auto-inlining */
	}

	return end - dst;
}

static char *xstrdup(const char *restrict s)
{
	size_t len = xstrlen(s) + 1;
	char *ptr = malloc(len);
	return ptr ? memcpy(ptr, s, len) : NULL;
}

static bool is_suffix(const char *restrict str, const char *restrict suffix)
{
	if (!str || !suffix)
		return FALSE;

	size_t lenstr = xstrlen(str);
	size_t lensuffix = xstrlen(suffix);

	if (lensuffix > lenstr)
		return FALSE;

	return (xstrcmp(str + (lenstr - lensuffix), suffix) == 0);
}

static inline bool is_prefix(const char *restrict str, const char *restrict prefix, size_t len)
{
	return !strncmp(str, prefix, len);
}

static inline bool is_bad_len_or_dir(const char *restrict path)
{
	size_t len = xstrlen(path);

	return ((len >= PATH_MAX) || (path[len - 1] == '/'));
}

static char *get_cwd_entry(const char *restrict cwdpath, char *entrypath, size_t *tokenlen)
{
	size_t len = xstrlen(cwdpath);
	char *end;

	if (istopdir(cwdpath))
		len = 0; /* "/" already ends with the separator */

	if (!is_prefix(entrypath, cwdpath, len) || entrypath[len] != '/')
		return NULL;

	entrypath += len + 1; /* Add 1 for trailing / */
	end = strchr(entrypath, '/');
	if (end)
		*tokenlen = end - entrypath;
	else
		*tokenlen = xstrlen(entrypath);
	DPRINTF_U(*tokenlen);

	return entrypath;
}

/*
 * The poor man's implementation of memrchr(3).
 * We are only looking for '/' and '.' in this program.
 * And we are NOT expecting a '/' at the end.
 * Ideally 0 < n <= xstrlen(s).
 */
#if defined(__GLIBC__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__DragonFly__)
#define xmemrchr(s, ch, n) memrchr(s, ch, n)
#else
static void *xmemrchr(uchar_t *restrict s, uchar_t ch, size_t n)
{
	if (!s || !n)
		return NULL;

	uchar_t *ptr = s + n;

	do {
		if (*--ptr == ch)
			return ptr;
	} while (s != ptr);

	return NULL;
}
#endif

/* A very simplified implementation, changes path */
static char *xdirname(char *path)
{
	char *base = xmemrchr((uchar_t *)path, '/', xstrlen(path));

	if (base == path)
		path[1] = '\0';
	else
		*base = '\0';

	return path;
}

static char *xbasename(char *path)
{
	char *base = xmemrchr((uchar_t *)path, '/', xstrlen(path)); // NOLINT

	return base ? base + 1 : path;
}

static inline char *xextension(const char *fname, size_t len)
{
	return xmemrchr((uchar_t *)fname, '.', len);
}

#ifndef NOUG
/*
 * One-shot cache for getpwuid/getgrgid. Returns the cached name if the
 * provided uid is the same as the previous uid. Returns xitoa(guid) if
 * the guid is not found in the password database.
 */
static char *getpwname(uid_t uid)
{
	static uint_t uidcache = UINT_MAX;
	static char *namecache;

	if (uidcache != uid) {
		struct passwd *pw = getpwuid(uid);

		uidcache = uid;
		namecache = pw ? pw->pw_name : NULL;
	}

	return namecache ? namecache : xitoa(uid);
}

static char *getgrname(gid_t gid)
{
	static uint_t gidcache = UINT_MAX;
	static char *grpcache;

	if (gidcache != gid) {
		struct group *gr = getgrgid(gid);

		gidcache = gid;
		grpcache = gr ? gr->gr_name : NULL;
	}

	return grpcache ? grpcache : xitoa(gid);
}
#endif

static inline bool getutil(char *util)
{
	return spawn("which", util, NULL, NULL, F_NORMAL | F_NOTRACE) == 0;
}

static inline bool tilde_is_home(const char *s)
{
	return s[0] == '~' && (s[1] == '\0' || s[1] == '/');
}

static inline bool tilde_is_home_strict(const char *s)
{
	return s[0] == '~' && s[1] == '/';
}

/*
 * Updates out with "dir/name or "/name"
 * Returns the number of bytes copied including the terminating NULL byte
 *
 * Note: dir and out must be PATH_MAX in length to avoid macOS fault
 */
static size_t mkpath(const char *dir, const char *name, char *out)
{
	size_t len = 0;

	/* same rational for being strict as abspath() */
	if (tilde_is_home_strict(name)) { //NOLINT
		len = xstrsncpy(out, home, PATH_MAX);
		--len;
		++name;
	} else if (name[0] != '/') { // NOLINT
		/* Handle root case */
		len = istopdir(dir) ? 1 : xstrsncpy(out, dir, PATH_MAX);
		out[len - 1] = '/'; // NOLINT
	}
	return (xstrsncpy(out + len, name, PATH_MAX - len) + len);
}

/* Assumes both the paths passed are directories */
static char *common_prefix(const char *path, char *prefix)
{
	const char *x = path, *y = prefix;
	char *sep;

	if (!path || !*path || !prefix)
		return NULL;

	if (!*prefix) {
		xstrsncpy(prefix, path, PATH_MAX);
		return prefix;
	}

	while (*x && *y && (*x == *y))
		++x, ++y;

	/* Strings are same */
	if (!*x && !*y)
		return prefix;

	/* Path is shorter */
	if (!*x && *y == '/') {
		xstrsncpy(prefix, path, y - path);
		return prefix;
	}

	/* Prefix is shorter */
	if (!*y && *x == '/')
		return prefix;

	/* Shorten prefix */
	prefix[y - prefix] = '\0';

	sep = xmemrchr((uchar_t *)prefix, '/', y - prefix);
	if (sep != prefix)
		*sep = '\0';
	else /* Just '/' */
		prefix[1] = '\0';

	return prefix;
}

/*
 * The library function realpath() resolves symlinks.
 * If there's a symlink in file list we want to show the symlink not what it's points to.
 * Resolves ./../~ in filepath
 */
static char *abspath(const char *filepath, char *cwd, char *buf)
{
	const char *path = filepath;
	bool allocated = FALSE;

	if (!path)
		return NULL;

	/* when dealing with tilde, we need to be strict.
	 * otherwise a file named "~" can end up expanding to
	 * $HOME and causing disaster */
	if (tilde_is_home_strict(path)) {
		cwd = home;
		path += 2; /* advance 2 bytes past the "~/" */
	} else if ((path[0] != '/') && !cwd) {
		cwd = getcwd(NULL, 0); // NOLINT
		if (!cwd)
			return NULL;
		allocated = TRUE;
	}

	size_t dst_size = 0, src_size = xstrlen(path), cwd_size = cwd ? xstrlen(cwd) : 0;
	size_t len = src_size;
	const char *src;
	char *dst;
	/*
	 * We need to add 2 chars at the end as relative paths may start with:
	 * ./ (find .)
	 * no separator (fd .): this needs an additional char for '/'
	 */
	char *resolved_path = buf ? buf : malloc(src_size + cwd_size + 2);

	if (!resolved_path) {
		if (allocated)
			free(cwd);
		return NULL;
	}

	/* Turn relative paths into absolute */
	if (path[0] != '/') {
		if (!cwd) {
			if (!buf)
				free(resolved_path);
			return NULL;
		}
		dst_size = xstrsncpy(resolved_path, cwd, cwd_size + 1) - 1;
		if (allocated)
			free(cwd);

		/* Drop the trailing '/' of cwd ("/" itself) so it is not doubled */
		if (dst_size && resolved_path[dst_size - 1] == '/')
			resolved_path[--dst_size] = '\0';
	} else
		resolved_path[0] = '\0';

	src = path;
	dst = resolved_path + dst_size;
	for (const char *next = NULL; next != path + src_size;) {
		next = memchr(src, '/', len);
		if (!next)
			next = path + src_size;

		if (next - src == 2 && src[0] == '.' && src[1] == '.') {
			if (dst - resolved_path) {
				dst = xmemrchr((uchar_t *)resolved_path, '/', dst - resolved_path);
				*dst = '\0';
			}
		} else if (next - src == 1 && src[0] == '.') {
			/* NOP */
		} else if (next - src) {
			*(dst++) = '/';
			xstrsncpy(dst, src, next - src + 1);
			dst += next - src;
		}

		src = next + 1;
		len = src_size - (src - path);
	}

	if (*resolved_path == '\0') {
		resolved_path[0] = '/';
		resolved_path[1] = '\0';
	}

	if (xstrlen(resolved_path) >= PATH_MAX) {
		if (!buf)
			free(resolved_path);
		else
			buf[0] = '\0';
		return NULL;
	}

	return resolved_path;
}

/* finds abspath of link pointed by filepath, taking cwd into account */
static char *bmtarget(const char *filepath, char *cwd, char *buf)
{
	char target[PATH_MAX + 1];
	ssize_t n = readlink(filepath, target, PATH_MAX);
	if (n != -1) {
		target[n] = '\0';
		return abspath(target, cwd, buf);
	}
	return NULL;
}

/**
 * shell_escape - Escape a string for safe shell usage with single quotes
 *
 * @poutbuf: Pointer to output buffer pointer. If *poutbuf is NULL, memory will be
 *           dynamically allocated. If *poutbuf is non-NULL, it must point to a
 *           buffer of at least *outlen bytes. In dynamic allocation mode, the
 *           caller is responsible for freeing the allocated memory.
 *
 * @note The logic works correctly with Unicode. The function operates on raw bytes
 *       (char by char), and its escaping strategy is single-quoting the entire string ('...').
 *       Inside POSIX single quotes, every byte is treated literally — no interpretation occurs
 *       at all. The only special case is the single quote character itself ('), which is handled.
 *
 *       Since UTF-8 encoded Unicode never produces a 0x27 (') byte in any multi-byte sequence
 *       sequence (all continuation bytes have the high bit set, 0x80–0xBF), the byte-by-byte
 *       copy in the default case faithfully preserves any UTF-8 content without corruption.
 *
 * @outlen: Pointer to the output buffer size. When input is provided:
 *          - The caller allocates a buffer and sets *outlen to its size
 *          - The buffer must be at least 3 bytes
 *          When poutbuf is NULL (dynamic allocation):
 *          - Set *outlen to the desired initial chunk size (or 0 for default 256)
 *          - It will be updated to track the allocated size
 *          - The caller must free the memory in *poutbuf when done
 *
 * @inbuf: The input string to escape (must not be NULL)
 *
 * Return value: On success, returns the length of the escaped string (not including
 *               the null terminator). On error, returns -1 and sets errno:
 *               - EINVAL: if outlen < 3 (for fixed buffers)
 *               - ENAMETOOLONG: if the output buffer is too small (for fixed buffers)
 *               - ENOMEM: if memory allocation fails (for dynamic buffers)
 *
 * Usage examples:
 *
 * Example 1: Using a fixed-size buffer (caller-allocated):
 *     char buf[256];
 *     size_t len = sizeof(buf);
 *     ssize_t result = shell_escape(&buf, &len, "my file.txt");
 *     if (result >= 0) {
 *         printf("Escaped: %s", buf);
 *     }
 *
 * Example 2: Using dynamic allocation (caller must free):
 *     char *escaped = NULL;
 *     size_t capacity = 0;  // 0 uses default initial size
 *     ssize_t result = shell_escape(&escaped, &capacity, "my file.txt");
 *     if (result >= 0) {
 *         printf("Escaped: %s", escaped);
 *         free(escaped);
 *     } else {
 *         fprintf(stderr, "Error: %s", strerror(errno));
 *     }
 *
 * Example 3: Dynamic allocation with specific initial size:
 *     char *escaped = NULL;
 *     size_t capacity = 512;  // Start with 512 byte chunks
 *     ssize_t result = shell_escape(&escaped, &capacity, input_path);
 *     if (result >= 0) {
 *         use_escaped_path(escaped);
 *         free(escaped);
 *     }
 */
static ssize_t shell_escape(char **poutbuf, size_t *outlen, const char *inbuf)
{
	size_t n = xstrlen(inbuf), w = 0;
	char *buf = *poutbuf;
	size_t buflen = 0;
	bool is_dynamic = (buf == NULL);

	if (!is_dynamic) {
		buf = *poutbuf;
		buflen = *outlen;
		if (buflen < 3) {
			errno = EINVAL;
			return -1;
		}
	}

	/* r=0: opening quote, r=1..n: escaped chars, r=n+1: closing quote */
	for (size_t r = 0; r < (n + 2); ++r) {
		/* 4 for the single quote case, 1 from NULL terminator */
		if (w + 5 >= buflen) {
			if (is_dynamic) {
				/* Grow buffer; realloc(NULL, ...) acts as malloc */
				size_t newsize = buflen + (*outlen > 0 ? *outlen : 256);
				char *newbuf = realloc(buf, newsize);
				if (!newbuf) {
					free(buf);
					*poutbuf = NULL;
					errno = ENOMEM;
					return -1;
				}
				buf = newbuf;
				buflen = newsize;
				*poutbuf = buf;
				*outlen = buflen;
			} else {
				errno = ENAMETOOLONG;
				return -1;
			}
		}

		if ((r == 0) || (r == (n + 1))) {
			buf[w++] = '\'';
			continue;
		}

		/* the only thing that has special meaning inside single * quotes are single quotes themselves */
		if (inbuf[r - 1] == '\'') {
			buf[w++] = '\''; /* end single quote */
			buf[w++] = '\\'; /* put \' so it's treated as literal single quote */
			buf[w++] = '\'';
			buf[w++] = '\''; /* start single quoting again */
		} else
			buf[w++] = inbuf[r - 1];
	}

	buf[w] = '\0'; // NOLINT
	return w;
}

static bool set_tilde_in_path(char *path)
{
	if (is_prefix(path, home, homelen)) {
		home[homelen] = path[homelen - 1];
		path[homelen - 1] = '~';
		return TRUE;
	}

	return FALSE;
}

static void reset_tilde_in_path(char *path)
{
	path[homelen - 1] = home[homelen];
	home[homelen] = '\0';
}

#ifndef NOX11
static void xterm_cfg(char *path)
{
	if (cfg.x11 && !g_state.picker) {
		/* Signal CWD change to terminal */
		printf("\033]7;file://%s%s\033\\", hostname, path);

		/* Set terminal window title */
		bool r = set_tilde_in_path(path);

		printf("\033]2;%s\007", r ? &path[homelen - 1] : path);
		fflush(stdout);

		if (r)
			reset_tilde_in_path(path);
	}
}
#endif

static bool convert_tilde(const char *path, char *buf)
{
	if (tilde_is_home(path)) {
		ssize_t len = xstrlen(home);
		ssize_t loclen = xstrlen(path);

		xstrsncpy(buf, home, len + 1);
		xstrsncpy(buf + len, path + 1, loclen);
		return true;
	}
	return false;
}

static int create_tmp_file(void)
{
	xstrsncpy(g_tmpfpath + tmpfplen - 1, messages[STR_TMPFILE], TMP_LEN_MAX - tmpfplen);

	int fd = mkstemp(g_tmpfpath);

	if (fd == -1) {
		DPRINTF_S(strerror(errno));
	}

	return fd;
}

static void msg(const char *message)
{
	fprintf(stderr, "%s\n", message);
}

#ifdef KEY_RESIZE
static void handle_key_resize(void)
{
	endwin();
	refresh();
}

/* Clear the old prompt from the info line to the botton of the screen */
static void clearoldprompt(void)
{
	move(xlines - 2, 0);
	clrtobot();
	handle_key_resize();
}
#endif

/* Messages show up at the bottom */
static inline void printmsg_nc(const char *msg)
{
	tolastln();
	addstr(msg);
	clrtoeol();
}

/* Shared by the several places that toggle the current context's color pair */
static void attron_curctx(void)
{
	attron(COLOR_PAIR(cfg.curctx + 1));
}

static void attroff_curctx(void)
{
	attroff(COLOR_PAIR(cfg.curctx + 1));
}

/* A prompt was cancelled: back to the status line, no message. statusbar() reads the working directory */
static void cancelled(void)
{
	statusbar(".");
}

static bool pills_on(void)
{
	return pill && !g_state.oldcolor;
}

static void printmsg(const char *msg)
{
	attron_curctx();
	if (pill && msg[0] && !g_state.oldcolor) {
		/* Rounded pill in the context color; the trailing space keeps prompt input off the cap */
		tolastln();
		int pair = msgcolor ? C_MSG : 0;
		size_t n = xstrlen(msg);

		while (n && msg[n - 1] == ' ') /* The pill fits the text tightly */
			--n;
		pill_open_pair(pair);
		addnstr(msg, (int)n);
		pill_close_pair(pair);
		clrtoeol();
	} else
		printmsg_nc(msg);
	attroff_curctx();
}

static void printwait(const char *msg, int *presel)
{
	printmsg(msg);
	if (presel) {
		*presel = MSGWAIT;
		if (ndents)
			xstrsncpy(g_ctx[cfg.curctx].c_name, pdents[cur].name, NAME_MAX + 1);
	}
}

static void printwarn(int *presel)
{
	printwait(strerror(errno), presel);
}

/* Save the name of the currently hovered entry, if any */
static void copycurname(char *lastname)
{
	xstrsncpy(lastname, ndents ? pdents[cur].name : "\0", NAME_MAX + 1);
}

/* Kill curses and display error before exiting */
static void printerr(int linenum)
{
	exitcurses();
	perror(xitoa(linenum));
	if (!g_state.picker && selpath)
		unlink(selpath);
	free(pselbuf);
	exit(1);
}

/* Prompts written as 'k'ey options separated by /, with the default in [] */
static char timeprompt[48]; /* Time type choices; the current one is the default */
static char sortprompt[100]; /* Sort choices; the current one is the default */
static bool sortagain; /* Ask for the next sort key again once the list is redrawn (t stays open until Esc) */

static bool is_choice_prompt(const char *prompt)
{
	static const uchar_t ids[] = {
		MSG_CP_MV_AS, MSG_CUR_SEL_OPTS, MSG_CUR_SEL_S, MSG_ALL_SEL, MSG_NEW_OPTS, MSG_CLI_MODE,
		MSG_SSN_OPTS, MSG_REMOTE_OPTS, MSG_ARCHIVE_OPTS
	};

	for (size_t i = 0; i < ELEMENTS(ids); ++i)
		if (prompt == messages[ids[i]])
			return TRUE;

	return prompt == timeprompt || prompt == sortprompt;
}

/* A choice spec is options separated by /, ending in ? */
static bool in_choice(const char *p)
{
	return *p && *p != '/' && *p != ']' && !(*p == '?' && !p[1]);
}

static const char *next_choice(const char *p)
{
	p += (*p == ']');
	return p + (*p == '/' || *p == '?');
}

/*
 * Draw a choice prompt as one pill per option. The default option (in []) is
 * a filled message pill, the others use the context color. The key to press
 * is capitalised and underlined: 'd'ir shows as Dir, e'x'tract as eXtract.
 */
static void printchoices(const char *spec, int sel)
{
	int defpair = msgcolor ? C_MSG : 0, pair;

	const char *p = spec;
	int idx = 0;

	tolastln();

	while (*p) {
		bool def, key = FALSE;
		int w = 0;

		if (*p == '[')
			++p;
		def = (idx++ == sel); /* The selected option (the default at first) is the filled pill */

		/* Option width; one that no longer fits (with caps and gap) ends the line, as in the status bar */
		for (const char *q = p; in_choice(q); ++q)
			w += (*q != '\'' && ((uchar_t)*q & 0xC0) != 0x80); /* Not the quotes or UTF-8 continuation bytes */
		if (getcurx(stdscr) + w + PILL_EXTRA >= xcols)
			break;

		pair = def ? defpair : cfg.curctx + 1;
		pill_open_pair(pair);
		for (; in_choice(p); ++p) {
			if (*p == '\'') {
				key = !key;
				key ? attron(A_UNDERLINE) : attroff(A_UNDERLINE);
			} else if ((uchar_t)*p >= 0x80) { /* A UTF-8 character such as an arrow, drawn whole */
				size_t n = 1;

				while (((uchar_t)p[n] & 0xC0) == 0x80)
					++n;
				addnstr(p, (int)n);
				p += n - 1;
			} else
				addch(key ? toupper((uchar_t)*p) : *p);
		}
		if (key)
			attroff(A_UNDERLINE);
		pill_close_pair(pair);

		p = next_choice(p);
	}

	/* Any other key cancels in every choice prompt; Left/Right can select Esc too */
	if (getcurx(stdscr) + 3 + PILL_EXTRA < xcols) {
		pair = (idx == sel) ? defpair : cfg.curctx + 1;
		pill_open_pair(pair);
		addstr("Esc");
		pill_close_pair(pair);
	}

	clrtoeol();
}

static void showprompt(const char *prompt, int sel)
{
	if (pills_on() && is_choice_prompt(prompt))
		printchoices(prompt, sel);
	else
		printmsg(prompt);
}

/* Keys (the quoted char) of the options of a choice prompt; returns their count, *def is the [default] index or -1 */
static int parse_choices(const char *spec, char *keys, int max, int *def)
{
	int n = 0;

	*def = -1;
	for (const char *p = spec; *p && n < max;) {
		if (*p == '[')
			*def = n, ++p;

		keys[n] = '\0';
		for (; in_choice(p); ++p)
			if (*p == '\'' && !keys[n]) {
				keys[n] = *++p;
				if (keys[n] == '^' && p[1] && p[1] != '\'') /* '^T' is Ctrl+T */
					keys[n] = CONTROL(p[1]);
			}
		++n;

		p = next_choice(p);
	}

	return n;
}

/*
 * Read one key. At a choice prompt drawn as pills, Left/Right move the filled pill
 * (the options, then Esc) and Enter picks it; typing an option's key still works.
 */
static int get_input(const char *prompt)
{
	wint_t ch[1];
	char keys[16];
	int sel = -1, def = -1, n = 0;
	bool pills = prompt && pills_on() && is_choice_prompt(prompt);

	if (pills) {
		n = parse_choices(prompt, keys, sizeof(keys), &def);
		sel = def;
	}

	for (;;) {
		if (prompt)
			showprompt(prompt, sel);
		cleartimeout();

		get_wch(ch);

#ifdef KEY_RESIZE
		while (*ch == KEY_RESIZE) {
			if (prompt) {
				clearoldprompt();
				xlines = LINES;
				showprompt(prompt, sel);
			}

			get_wch(ch);
		}
#endif
		if (pills && (*ch == KEY_LEFT || *ch == KEY_RIGHT)) {
			sel = (sel < 0) ? (*ch == KEY_RIGHT ? 0 : n) : (sel + (*ch == KEY_RIGHT ? 1 : n)) % (n + 1);
			continue;
		}

		settimeout();
		if (pills && *ch == '\r' && sel != def) /* Enter picks the selected pill: its key, or cancel on Esc */
			return (sel >= 0 && sel < n && keys[sel]) ? (uchar_t)keys[sel] : CONTROL('[');
		return (int)*ch;
	}
}

/* Ask until one of the keys in valid, or Esc, is pressed; returns that key or ESC. Other keys are ignored */
static int get_input_in(const char *prompt, const char *valid)
{
	int r;

	do
		r = get_input(prompt);
	while (r != ESC && !(r > 0 && r < 0x100 && strchr(valid, r)));

	return r;
}

/* y or n (either case, as 'y' or 'n'), or ESC */
static int get_yn(const char *prompt)
{
	int r = get_input_in(prompt, "yYnN");

	return TOLOWER(r);
}

static bool isselfileempty(void)
{
	struct stat sb;

	return (stat(selpath, &sb) == -1) || (!sb.st_size);
}

/* msg is the prompt. Enter picks Sel unless it is MSG_CUR_SEL_OPTS. All (MSG_ALL_SEL) is the directory, like Cur */
static int get_cur_or_sel(uchar_t msg)
{
	bool sel = (selbufpos || !isselfileempty());

	/* Check both local buffer and selection file for external selection */
	if (sel && ndents) {
		/* If selection is preferred and we have a local selection, return selection.
		 * Always show the prompt in case of an external selection.
		 */
		if (cfg.prefersel && selbufpos)
			return 's';

		int choice = get_input(messages[msg]);

		if (choice == '\r' && msg != MSG_CUR_SEL_OPTS)
			choice = 's';
		else if (choice == 'a' && msg == MSG_ALL_SEL)
			choice = 'c';

		return ((choice == 'c' || choice == 's') ? choice : 0);
	}

	if (sel)
		return 's';

	if (ndents)
		return 'c';

	return 0;
}

static void xdelay(useconds_t delay)
{
	refresh();
	usleep(delay);
}

static uint_t entries_in_file(int fd, char *buf, size_t buflen, const char delim)
{
	ssize_t len;
	uint_t count = 0;

	while ((len = read(fd, buf, buflen)) > 0)
		while (len)
			count += (buf[--len] == delim);

	/* For all use cases 0 count is considered as error */
	return ((len < 0) ? 0 : ((delim != NUL_CHAR) ? count : ++count));
}

static bool show_content_in_floating_window(char *content, size_t content_len, enum action *action, bool perfile);
static bool fw_yesno; /* y confirms (returns TRUE); n/q/Esc returns FALSE */
static const char *fw_title; /* Optional title on the top border of non-per-file popups */
static const char *fw_yes_label; /* Footer label of the y entry */
static bool fw_pick; /* Arrows move the highlighted row; another key closes the popup and is returned in fw_key */
static int fw_sel; /* The highlighted content line; line 0 is a header */
static wint_t fw_key;

/* Lists the selection in a floating window; returns 'y' to proceed, else 'n' */
static int confirm_list(bool use_trash)
{
	char title[64];
	struct stat sb;
	char *buf;
	int ret = 'n';
	int fd = open(selpath, O_RDONLY);

	if (fd == -1)
		return ret;

	if (fstat(fd, &sb) == -1 || sb.st_size <= 0 || !(buf = malloc((size_t)sb.st_size + 1))) {
		close(fd);
		return ret;
	}

	ssize_t len = read(fd, buf, (size_t)sb.st_size);

	close(fd);
	if (len <= 0) {
		free(buf);
		return ret;
	}

	/* Entries are NUL separated: show one per line, relative to the current directory */
	char cwd[PATH_MAX];
	size_t cwdlen = getcwd(cwd, sizeof(cwd)) ? xstrlen(cwd) : 0;
	char *out = malloc((size_t)len + 1), *o = out;

	if (!out) {
		free(buf);
		return ret;
	}

	for (ssize_t i = 0; i < len; ) {
		char *e = buf + i;
		size_t elen = strnlen(e, (size_t)(len - i));

		if (cwdlen && !strncmp(e, cwd, cwdlen) && (cwdlen == 1 || e[cwdlen] == '/')) {
			size_t skip = (cwdlen == 1) ? 1 : cwdlen + 1;

			if (elen > skip) {
				e += skip;
				elen -= skip;
			}
		}
		memcpy(o, e, elen);
		o += elen;
		*o++ = '\n';
		i += (ssize_t)strnlen(buf + i, (size_t)(len - i)) + 1;
	}
	*o = '\0';
	free(buf);
	buf = out;
	len = o - out;

	snprintf(title, sizeof(title), "%s %d file(s)?", use_trash ? "Trash" : "Delete (rm -rf)", nselected);
	fw_yesno = TRUE;
	fw_title = title;
	fw_yes_label = use_trash ? "Trash" : "Delete";
	if (show_content_in_floating_window(buf, (size_t)len, NULL, FALSE))
		ret = 'y';
	fw_yesno = FALSE;
	fw_title = NULL;

	free(buf);
	return ret;
}

static char confirm_force(bool selection, bool use_trash)
{
	char str[300];

	/* Count selection from file when nothing is selected */
	if (selection && (nselected == 0)) {
		int fd = open(selpath, O_RDONLY);

		if (fd != -1) {
			nselected = entries_in_file(fd, str, 300, NUL_CHAR);
			close(fd);
		} else {
			printwarn(NULL);
			return '\0';
		}
	}

	/* Note: ideally we should use utils[UTIL_RM_RF] instead of the "rm -rf" string */
	int r = snprintf(str, 20, "%s", use_trash ? "Trash" : "rm -rf");

	if (selection) {
		r = confirm_list(use_trash);

		/* Double confirm on removal of more than 10 files */
		if (!use_trash && (nselected > RM_RECONFIRM) && r == 'y')
			r = get_yn("Are you sure? [y/n]");
	} else {
		snprintf(str + r, 280, " '%s'? [y/n]", pdents[cur].name);
		r = get_yn(str);
	}

	return (r == 'y') ? 'f' : '\0'; /* forceful for rm; n or Esc cancels */
}

/* Writes buflen char(s) from buf to a file */
static void writesel(const char *buf, const size_t buflen)
{
	if (!selpath)
		return;

	int fd = open(selpath, O_CREAT | O_WRONLY | O_TRUNC, S_IWUSR | S_IRUSR);

	if (fd != -1) {
		if (write(fd, buf, buflen) != (ssize_t)buflen)
			printwarn(NULL);
		close(fd);
	} else
		printwarn(NULL);
}

static void appendfpath(const char *path, const size_t len)
{
	if ((selbufpos >= selbuflen) || ((len + 3) > (selbuflen - selbufpos))) {
		selbuflen += PATH_MAX;
		pselbuf = xrealloc(pselbuf, selbuflen);
		if (!pselbuf)
			errexit();
	}

	selbufpos += xstrsncpy(pselbuf + selbufpos, path, len);
}

static void selbufrealloc(const size_t alloclen)
{
	if ((selbufpos + alloclen) > selbuflen) {
		selbuflen = ALIGN_UP(selbufpos + alloclen, PATH_MAX);
		pselbuf = xrealloc(pselbuf, selbuflen);
		if (!pselbuf)
			errexit();
	}
}

/* Write selected file paths to fd, linefeed separated */
static size_t seltofile(int fd, uint_t *pcount, const char *separator)
{
	uint_t lastpos, count = 0;
	char *pbuf = pselbuf;
	size_t pos = 0;
	ssize_t len, prefixlen = 0, initlen = 0;

	if (pcount)
		*pcount = 0;

	if (!selbufpos)
		return 0;

	lastpos = selbufpos - 1;

	if (listpath) {
		prefixlen = (ssize_t)xstrlen(listroot);
		initlen = (ssize_t)xstrlen(listpath);
	}

	while (pos <= lastpos) {
		DPRINTF_S(pbuf);
		len = (ssize_t)xstrlen(pbuf);

		if (!listpath || !is_prefix(pbuf, listpath, initlen)) {
			if (write(fd, pbuf, len) != len)
				return pos;
		} else {
			if (write(fd, listroot, prefixlen) != prefixlen)
				return pos;
			if (write(fd, pbuf + initlen, len - initlen) != (len - initlen))
				return pos;
		}

		pos += len;
		if (pos <= lastpos) {
			if (write(fd, separator, 1) != 1)
				return pos;
			pbuf += len + 1;
		}
		++pos;
		++count;
	}

	if (pcount)
		*pcount = count;

	return pos;
}

/* List selection from selection file (another instance) */
static bool listselfile(void)
{
	if (isselfileempty())
		return FALSE;

	snprintf(g_buf, CMD_LEN_MAX, "tr \'\\0\' \'\\n\' < '%s'", selpath);
	spawn(utils[UTIL_SH_EXEC], g_buf, NULL, NULL, F_CLI | F_CONFIRM);

	return TRUE;
}

/* Reset selection indicators */
static void resetselind(void)
{
	for (int r = 0; r < ndents; ++r)
		if (pdents[r].flags & FILE_SELECTED)
			pdents[r].flags &= ~FILE_SELECTED;
}

static void startselection(void)
{
	if (!g_state.selmode) {
		g_state.selmode = 1;
		nselected = 0;

		if (selbufpos) {
			resetselind();
			writesel(NULL, 0);
			selbufpos = 0;
		}
	}
}

static void clearselection(void)
{
	nselected = 0;
	selbufpos = 0;
	g_state.selmode = 0;
	writesel(NULL, 0);
}

static char *findinsel(char *startpos, int len)
{
	if (!selbufpos)
		return FALSE;

	if (!startpos)
		startpos = pselbuf;

	char *found = startpos;
	size_t buflen = selbufpos - (startpos - pselbuf);

	while (1) {
		/* memmem(3): not specified in POSIX.1, but present on a number of other systems. */
		found = memmem(found, buflen - (found - startpos), g_sel, len);
		if (!found)
			return NULL;
		if (found == startpos || *(found - 1) == '\0')
			return found;
		found += len; /* We found g_sel as a substring of a path, move forward */
		if (found >= startpos + buflen)
			return NULL;
	}
}

static int markcmp(const void *va, const void *vb)
{
	const selmark *ma = (selmark*)va;
	const selmark *mb = (selmark*)vb;

	return ma->startpos - mb->startpos;
}

/* scanselforpath() must be called before calling this */
static inline void findmarkentry(size_t len, struct entry *dentp)
{
	if (!(dentp->flags & FILE_SCANNED)) {
		if (findinsel(findselpos, len + xstrsncpy(g_sel + len, dentp->name, dentp->nlen)))
			dentp->flags |= FILE_SELECTED;
		dentp->flags |= FILE_SCANNED;
	}
}

/*
 * scanselforpath() must be called before calling this
 * pathlen = length of path + 1 (+1 for trailing slash)
 */
static void invertselbuf(const int pathlen)
{
	size_t len, endpos, shrinklen = 0, alloclen = 0;
	char * const pbuf = g_sel + pathlen;
	char *found;
	int i, nmarked = 0, prev = 0;
	struct entry *dentp;
	selmark *marked = malloc(nselected * sizeof(selmark));

	if (!marked) {
		printwarn(NULL);
		return;
	}

	/* First pass: inversion */
	for (i = 0; i < ndents; ++i) {
		dentp = &pdents[i];

		/* Ensure off-screen entries are reconciled with selbuf before inversion. */
		findmarkentry(pathlen, dentp);

		if (dentp->flags & FILE_SELECTED) {
			dentp->flags ^= FILE_SELECTED; /* Clear selection status */
			len = pathlen + xstrsncpy(pbuf, dentp->name, NAME_MAX);
			found = findinsel(findselpos, len);
			if (found) {
				if (findselpos == found)
					findselpos += len;

				if (nmarked && (found
				    == (marked[nmarked - 1].startpos + marked[nmarked - 1].len)))
					marked[nmarked - 1].len += len;
				else {
					marked[nmarked].startpos = found;
					marked[nmarked].len = len;
					++nmarked;
				}

				--nselected;
				shrinklen += len; /* buffer size adjustment */
			} else {
				dentp->flags |= FILE_SELECTED;
				alloclen += pathlen + dentp->nlen;
			}
		} else {
			dentp->flags |= FILE_SELECTED;
			alloclen += pathlen + dentp->nlen;
		}
	}

	/*
	 * Files marked for deselection could be found in arbitrary order.
	 * Sort by appearance in selection buffer.
	 * With entries sorted we can merge adjacent ones allowing us to
	 * move them in a single go.
	 */
	qsort(marked, nmarked, sizeof(selmark), &markcmp);

	/* Some files might be adjacent. Merge them into a single entry */
	for (i = 1; i < nmarked; ++i) {
		if (marked[i].startpos == marked[prev].startpos + marked[prev].len)
			marked[prev].len += marked[i].len;
		else
			marked[++prev] = marked[i];
	}

	/*
	 * Number of entries is increased by encountering a non-adjacent entry
	 * After we finish the loop we should increment it once more.
	 */

	if (nmarked) /* Make sure there is something to deselect */
		nmarked = prev + 1;

	/* Using merged entries remove unselected chunks from selection buffer */
	for (i = 0; i < nmarked; ++i) {
		/*
		 * found: points to where the current block starts
		 *        variable is recycled from previous for readability
		 * endpos: points to where the the next block starts
		 *         area between the end of current block (found + len)
		 *         and endpos is selected entries. This is what we are
		 *         moving back.
		 */
		found = marked[i].startpos;
		endpos = (i + 1 == nmarked ? selbufpos : (size_t)(marked[i + 1].startpos - pselbuf));
		len = marked[i].len;

		/* Move back only selected entries. No selected memory is moved twice */
		memmove(found, found + len, endpos - (found + len - pselbuf));
	}

	free(marked);

	/* Buffer size adjustment */
	selbufpos -= shrinklen;

	selbufrealloc(alloclen);

	/* Second pass: append newly selected to buffer */
	for (i = 0; i < ndents; ++i) {
		if (pdents[i].flags & FILE_SELECTED) {
			len = pathlen + xstrsncpy(pbuf, pdents[i].name, NAME_MAX);
			appendfpath(g_sel, len);
			++nselected;
		}
	}

	nselected ? writesel(pselbuf, selbufpos - 1) : clearselection();
}

/*
 * scanselforpath() must be called before calling this
 * pathlen = length of path + 1 (+1 for trailing slash)
 */
static void addtoselbuf(const int pathlen, int startid, int endid)
{
	int i;
	size_t len, alloclen = 0;
	struct entry *dentp;
	char *found;
	char * const pbuf = g_sel + pathlen;

	/* Remember current selection buffer position */
	for (i = startid; i <= endid; ++i) {
		dentp = &pdents[i];

		if (findselpos) {
			len = pathlen + xstrsncpy(pbuf, dentp->name, NAME_MAX);
			found = findinsel(findselpos, len);
			if (found) {
				dentp->flags |= (FILE_SCANNED | FILE_SELECTED);
				if (found == findselpos) {
					findselpos += len;
					if (findselpos == (pselbuf + selbufpos))
						findselpos = NULL;
				}
			} else
				alloclen += pathlen + dentp->nlen;
		} else
			alloclen += pathlen + dentp->nlen;
	}

	selbufrealloc(alloclen);

	for (i = startid; i <= endid; ++i) {
		if (!(pdents[i].flags & FILE_SELECTED)) {
			len = pathlen + xstrsncpy(pbuf, pdents[i].name, NAME_MAX);
			appendfpath(g_sel, len);
			++nselected;
			pdents[i].flags |= (FILE_SCANNED | FILE_SELECTED);
		}
	}

	writesel(pselbuf, selbufpos - 1); /* Truncate NULL from end */
}

/* Removes g_sel from selbuf */
static void rmfromselbuf(size_t len)
{
	char *found = findinsel(findselpos, len);
	if (!found)
		return;

	memmove(found, found + len, selbufpos - (found + len - pselbuf));
	selbufpos -= len;

	nselected ? writesel(pselbuf, selbufpos - 1) : clearselection();
}

static int scanselforpath(const char *path, bool getsize)
{
	if (!path[1]) { /* path should always be at least two bytes (including NULL) */
		g_sel[0] = '/';
		findselpos = pselbuf;
		return 1; /* Length of '/' is 1 */
	}

	size_t off = xstrsncpy(g_sel, path, PATH_MAX);

	g_sel[off - 1] = '/';
	/*
	 * We set findselpos only here. Directories can be listed in arbitrary order.
	 * This is the best best we can do for remembering position.
	 */
	findselpos = findinsel(NULL, off);

	if (getsize)
		return off;
	return (findselpos ? off : 0);
}

/* Finish selection procedure before an operation */
static void rmtmpfile(void)
{
	if (unlink(g_tmpfpath)) {
		DPRINTF_S(strerror(errno));
		printwarn(NULL);
	}
}

static void endselection(bool endselmode)
{
	if (endselmode && g_state.selmode)
		g_state.selmode = 0;

	/* The code below is only for listing mode */
	if (!listpath || !selbufpos)
		return;

	size_t len, alloclen = 0, prefixlen = xstrlen(listroot), initlen = xstrlen(listpath);
	char *pbuf = pselbuf, *end = pselbuf + selbufpos, *buf, *dst;

	/* Size the translated selection before replacing any paths. */
	while (pbuf < end) {
		len = xstrlen(pbuf) + 1;
		if (is_prefix(pbuf, listpath, initlen)
		    && (pbuf[initlen] == '/' || pbuf[initlen] == '\0'))
			len = len - initlen + prefixlen;
		if (len > UINT_MAX - alloclen) {
			errno = ENOMEM;
			errexit();
		}
		alloclen += len;
		pbuf += xstrlen(pbuf) + 1;
	}

	if (!alloclen)
		return;

	buf = malloc(alloclen);
	if (!buf)
		errexit();

	/* Keep filesystem names literal and preserve the NUL separators. */
	for (pbuf = pselbuf, dst = buf; pbuf < end; pbuf += len) {
		len = xstrlen(pbuf) + 1;
		if (is_prefix(pbuf, listpath, initlen)
		    && (pbuf[initlen] == '/' || pbuf[initlen] == '\0')) {
			memcpy(dst, listroot, prefixlen); // NOLINT
			dst += prefixlen;
			memcpy(dst, pbuf + initlen, len - initlen);
			dst += len - initlen;
		} else {
			memcpy(dst, pbuf, len);
			dst += len;
		}
	}

	free(pselbuf);
	pselbuf = buf;
	selbufpos = selbuflen = alloclen;
	findselpos = NULL;

	writesel(pselbuf, selbufpos - 1);
}

/* Returns: 1 - success, 0 - none selected, -1 - other failure */
static int editselection(bool allowemptysel)
{
	int ret = -1;
	int fd, lines = 0;
	ssize_t count;
	struct stat sb;
	time_t mtime;

	if (!allowemptysel && !selbufpos) /* External selection is only editable at source */
		return listselfile();

	fd = create_tmp_file();
	if (fd == -1) {
		DPRINTF_S("couldn't create tmp file");
		return -1;
	}

	if (!allowemptysel)
		seltofile(fd, NULL, NEWLINE);
	if (close(fd)) {
		DPRINTF_S(strerror(errno));
		return -1;
	}

	/* Save the last modification time */
	if (stat(g_tmpfpath, &sb)) {
		DPRINTF_S(strerror(errno));
		rmtmpfile();
		return -1;
	}
	mtime = sb.st_mtime;

	spawn((cfg.waitedit ? enveditor : editor), g_tmpfpath, NULL, NULL, F_CLI);

	fd = open(g_tmpfpath, O_RDONLY);
	if (fd == -1) {
		DPRINTF_S(strerror(errno));
		rmtmpfile();
		return -1;
	}

	fstat(fd, &sb);

	if (mtime == sb.st_mtime) {
		DPRINTF_S("selection is not modified");
		if (unlink(g_tmpfpath)) {
			DPRINTF_S(strerror(errno));
			printwarn(NULL);
			goto emptyedit;
		}
		return 1;
	}

	if (allowemptysel)
		selbufrealloc(sb.st_size);
	else if (sb.st_size > selbufpos) {
		DPRINTF_S("edited buffer larger than previous");
		rmtmpfile();
		goto emptyedit;
	}

	count = read(fd, pselbuf, selbuflen);
	if (count < 0) {
		DPRINTF_S(strerror(errno));
		printwarn(NULL);
		close(fd);
		rmtmpfile();
		goto emptyedit;
	}

	if (close(fd) || unlink(g_tmpfpath)) {
		DPRINTF_S(strerror(errno));
		printwarn(NULL);
		goto emptyedit;
	}

	if (!count) {
		ret = 1;
		goto emptyedit;
	}

	resetselind();
	selbufpos = count;
	/* The last character should be '\n' */
	pselbuf[--count] = '\0';
	for (--count; count > 0; --count) {
		/* Replace every '\n' that separates two paths */
		if (pselbuf[count] == '\n' && pselbuf[count + 1] == '/') {
			++lines;
			pselbuf[count] = '\0';
		}
	}

	/* Add a line for the last file */
	++lines;

	if (!allowemptysel && (lines > nselected)) {
		DPRINTF_S("files added to selection");
		goto emptyedit;
	}

	nselected = lines;
	writesel(pselbuf, selbufpos - 1);

	return 1;

emptyedit:
	resetselind();
	clearselection();
	return ret;
}

static bool selsafe(void)
{
	/* Fail if selection file path not generated */
	if (!selpath) {
		printmsg(messages[MSG_SEL_MISSING]);
		return FALSE;
	}

	/* Fail if selection file path isn't accessible */
	if (access(selpath, R_OK | W_OK) == -1) {
		errno == ENOENT ? printmsg(messages[MSG_0_SELECTED]) : printwarn(NULL);
		return FALSE;
	}

	return TRUE;
}

static void export_file_list(void)
{
	if (!ndents)
		return;

	struct entry *pdent = pdents;
	int fd = create_tmp_file();

	if (fd == -1) {
		DPRINTF_S(strerror(errno));
		return;
	}

	for (int r = 0; r < ndents; ++pdent, ++r) {
		if (write(fd, pdent->name, pdent->nlen - 1) != (pdent->nlen - 1))
			break;

		if ((r != ndents - 1) && (write(fd, "\n", 1) != 1))
			break;
	}

	if (close(fd)) {
		DPRINTF_S(strerror(errno));
	}

	spawn(editor, g_tmpfpath, NULL, NULL, F_CLI);

	if (get_yn(messages[MSG_RM_TMP]) == 'y' && unlink(g_tmpfpath)) {
		DPRINTF_S(strerror(errno));
	}
}

static bool init_fcolors(void)
{
	const char *f_colors = getenv(env_cfg[NNN_FCOLORS]);

	if (!f_colors || !*f_colors)
		f_colors = gcolors;

	for (uchar_t id = C_BLK; *f_colors && id <= C_SIZ; ++id) {
		fcolors[id] = xchartohex(*f_colors) << 4;
		if (*++f_colors) {
			fcolors[id] += xchartohex(*f_colors);
			if (fcolors[id])
				pair_init(id, fcolors[id], -1);
		} else
			return FALSE;
		++f_colors;
	}

	return TRUE;
}

/* Initialize curses mode */
static bool initcurses(void *oldmask)
{
#ifdef NOMOUSE
	(void) oldmask;
#endif

	if (g_state.picker) {
		if (!newterm(NULL, stderr, stdin)) {
			msg("newterm!");
			return FALSE;
		}
	} else if (!initscr()) {
		msg("initscr!");
		DPRINTF_S(getenv("TERM"));
		return FALSE;
	}

	cbreak();
	noecho();
	nonl();
	//intrflush(stdscr, FALSE);
	keypad(stdscr, TRUE);
#ifdef NCURSES_VERSION
	define_key("\033[I", KEY_FOCUS_GAINED);
	define_key("\033[O", KEY_FOCUS_LOST);
#endif
#ifndef NOMOUSE
#if NCURSES_MOUSE_VERSION <= 1
	mousemask(BUTTON1_PRESSED | BUTTON1_DOUBLE_CLICKED | BUTTON2_PRESSED | BUTTON3_PRESSED
		  | BUTTON1_CLICKED | BUTTON2_CLICKED | BUTTON3_CLICKED, (mmask_t *)oldmask);
#else
	mousemask(BUTTON1_PRESSED | BUTTON2_PRESSED | BUTTON3_PRESSED | BUTTON4_PRESSED
		  | BUTTON5_PRESSED | BUTTON1_CLICKED | BUTTON2_CLICKED | BUTTON3_CLICKED,
		  (mmask_t *)oldmask);
#endif
	mouseinterval(0);
#endif
	curs_set(FALSE); /* Hide cursor */
#ifdef NOBRAILLE
	leaveok(stdscr, TRUE); /* Skip precise cursor placement during normal redraws */
#endif

	char *colors = getenv(env_cfg[NNN_COLORS]);

	if (colors || !getenv("NO_COLOR")) {
		uint_t *pcode;
		bool ext = FALSE;

		at256_setup();
		start_color();
		use_default_colors();

		/* Initialize file colors */
		if (COLORS >= COLOR_256) {
			if (!(g_state.oldcolor || init_fcolors())) {
				exitcurses();
				msg(env_cfg[NNN_FCOLORS]);
				return FALSE;
			}
		} else
			g_state.oldcolor = 1;

		DPRINTF_D(COLORS);
		DPRINTF_D(COLOR_PAIRS);

		if (colors && *colors == '#') {
			char *sep = strchr(colors, ';');

			if (!g_state.oldcolor && COLORS >= COLOR_256) {
				++colors;
				ext = TRUE;

				/*
				 * If fallback colors are specified, set the separator
				 * to NULL so we don't interpret separator and fallback
				 * if fewer than CTX_MAX xterm 256 colors are specified.
				 */
				if (sep)
					*sep = '\0';
			} else {
				colors = sep; /* Detect if 8 colors fallback is appended */
				if (colors)
					++colors;
			}
		}

		/* Get and set the context colors */
		for (uchar_t i = 0; i < CTX_MAX; ++i) {
			pcode = &g_ctx[i].color;

			if (colors && *colors) {
				if (ext) {
					*pcode = xchartohex(*colors) << 4;
					if (*++colors)
						fcolors[i + 1] = *pcode += xchartohex(*colors);
					else { /* Each color code must be 2 hex symbols */
						exitcurses();
						msg(env_cfg[NNN_COLORS]);
						return FALSE;
					}
				} else {
					*pcode = (*colors < '0' || *colors > '7') ? 4 : *colors - '0';
					fcolors[i + 1] = *pcode;
				}
				++colors;
			} else
				*pcode = 4;

			pair_init(i + 1, *pcode, -1);
		}
	}
#ifdef ICONS_ENABLED
	if (!g_state.oldcolor) {
		for (uint_t i = 0; i < ELEMENTS(init_colors); ++i)
			pair_init(C_SIZ + 1 + init_colors[i], init_colors[i], -1);
	}
#endif

	/* Message pills get their own color so they stand out from the status pills */
	if (!g_state.oldcolor && COLORS >= COLOR_256 && COLOR_PAIRS > C_MSG) {
		const char *env = getenv("NNN_MSGCOLOR");
		int mc = (env && *env) ? atoi(env) : 208;

		pair_init(C_MSG, (mc >= 0 && mc < COLOR_256) ? mc : 208, -1);
		msgcolor = TRUE;
	}

	/* zsh-prompt colours for the top line git segment: white on #008400 (clean) / #d6000c (changes) */
	if (!g_state.oldcolor && COLORS >= COLOR_256 && COLOR_PAIRS > C_GIT + 5) {
		/* Redefine three unused greys to the exact prompt colours when the terminal allows (themes remap the palette) */
		int white = 15, bgs[2] = {28, 160};

		if (can_change_color()) {
			init_color(232, 1000, 1000, 1000);
			init_color(233, 0, 518, 0);
			init_color(234, 842, 0, 48);
			white = 232;
			bgs[0] = 233;
			bgs[1] = 234;
			gitrgb = TRUE;
		}
		for (int k = 0; k < 2; ++k) {
			int bg = bgs[k];

			pair_init(C_GIT + (3 * k) + 1, white, bg);
			pair_init(C_GIT + (3 * k) + 2, bg, -1);
		}
		gitpairs = TRUE;
	}

	/* Purple pill for the ssh user@host segment */
	if (!g_state.oldcolor && COLORS >= COLOR_256 && COLOR_PAIRS > C_SSH + 2) {
		const char *env = getenv("NNN_SSHCOLOR");
		int sc = (env && *env) ? atoi(env) : 98;

		sshbg = (sc >= 0 && sc < COLOR_256) ? sc : 98;
		if (!(env && *env) && can_change_color()) { /* the prompt's #6f42c1 */
			init_color(235, 435, 259, 757);
			sshbg = 235;
		}
		int white = 15;

		if (can_change_color()) { /* themes remap color 15, which dims the text */
			init_color(236, 1000, 1000, 1000);
			white = 236;
		}
		pair_init(C_SSH, white, sshbg);
		pair_init(C_SSH + 2, sshbg, -1);
		sshpairs = TRUE;
	}

	if (!g_state.oldcolor && COLORS >= COLOR_256 && COLOR_PAIRS > C_CTX)
		pair_init(C_CTX, 244, -1);

	settimeout(); /* One second */
	set_escdelay(25);
	return TRUE;
}

/* No NULL check here as spawn() guards against it */
static char *parseargs(char *cmd, char **argv, int *pindex)
{
	int count = 0;
	size_t len = xstrlen(cmd) + 1;
	char *line = malloc(len);

	if (!line) {
		DPRINTF_S("malloc()!");
		return NULL;
	}

	xstrsncpy(line, cmd, len);
	argv[count++] = line;
	cmd = line;

	while (*line) { // NOLINT
		if (ISBLANK(*line)) {
			*line++ = '\0';

			if (!*line) // NOLINT
				break;

			argv[count++] = line;
			if (count == EXEC_ARGS_MAX) {
				count = -1;
				break;
			}
		}

		++line;
	}

	if (count == -1 || count > (EXEC_ARGS_MAX - 4)) { /* 3 args and last NULL */
		free(cmd);
		cmd = NULL;
		DPRINTF_S("NULL or too many args");
	}

	*pindex = count;
	return cmd;
}

static void enable_signals(void)
{
	struct sigaction dfl_act = {.sa_handler = SIG_DFL};

	sigaction(SIGHUP, &dfl_act, NULL);
	sigaction(SIGINT, &dfl_act, NULL);
	sigaction(SIGQUIT, &dfl_act, NULL);
	sigaction(SIGTSTP, &dfl_act, NULL);
	sigaction(SIGWINCH, &dfl_act, NULL);
}

static pid_t xfork(uchar_t flag)
{
	pid_t p = fork();

	if (p > 0) {
		/* the parent ignores the interrupt, quit and hangup signals */
		sigaction(SIGHUP, &(struct sigaction){.sa_handler = SIG_IGN}, &oldsighup);
		sigaction(SIGTSTP, &(struct sigaction){.sa_handler = SIG_DFL}, &oldsigtstp);
		sigaction(SIGWINCH, &(struct sigaction){.sa_handler = SIG_IGN}, &oldsigwinch);
	} else if (p == 0) {
		/* We create a grandchild to detach */
		if (flag & F_NOWAIT) {
			p = fork();

			if (p > 0)
				_exit(EXIT_SUCCESS);

			if (p == 0) {
				enable_signals();
				setsid();
				return p;
			}

			perror("fork");
			_exit(EXIT_FAILURE);
		}

		/* So they can be used to stop the child */
		enable_signals();
	}

	/* This is the parent waiting for the child to create grandchild */
	if (flag & F_NOWAIT)
		waitpid(p, NULL, 0);

	if (p == -1)
		perror("fork");
	return p;
}

static int join(pid_t p, uchar_t flag)
{
	int status = 0xFFFF;

	if (!(flag & F_NOWAIT)) {
		/* wait for the child to exit */
		do {
		} while (waitpid(p, &status, 0) == -1);

		if (WIFEXITED(status)) {
			status = WEXITSTATUS(status);
			DPRINTF_D(status);
		}
	}

	/* restore parent's signal handling */
	sigaction(SIGHUP, &oldsighup, NULL);
	sigaction(SIGTSTP, &oldsigtstp, NULL);
	sigaction(SIGWINCH, &oldsigwinch, NULL);

	return status;
}

/*
 * Spawns a child process. Behaviour can be controlled using flag.
 * Limited to 3 arguments to a program, flag works on bit set.
 */
static int spawn(char *command, char *arg1, char *arg2, char *arg3, ushort_t flag)
{
	pid_t pid;
	int index = 0, retstatus = 0xFFFF;
	char *argv[EXEC_ARGS_MAX] = {0};
	char *cmd = NULL;

	if (!command || !*command)
		return retstatus;

	if (flag & F_MULTI) {
		cmd = parseargs(command, argv, &index);
		if (!cmd)
			return -1;
	} else
		argv[index++] = command;

	if (arg1)
		argv[index++] = arg1;

	if (arg2)
		argv[index++] = arg2;

	if (arg3)
		argv[index] = arg3;

	if (flag & F_NORMAL)
		exitcurses();

	pid = xfork(flag);
	if (pid == 0) {
		/* Suppress stdout and stderr */
		if (flag & F_NOTRACE) {
			if (flag & F_NOSTDIN)
				dup2(devnullfd, STDIN_FILENO); // NOLINT
			dup2(devnullfd, STDOUT_FILENO); // NOLINT
			dup2(devnullfd, STDERR_FILENO); // NOLINT
		} else if (flag & F_TTY) {
			/* If stdout has been redirected to a non-tty, force output to tty */
			if (!isatty(STDOUT_FILENO)) {
				int fd = open(ctermid(NULL), O_WRONLY, 0200);
				dup2(fd, STDOUT_FILENO);
				close(fd);
			}
		}

		execvp(*argv, argv);
		_exit(EXIT_SUCCESS);
	}

	/* pid != 0 */
	retstatus = join(pid, flag);
	DPRINTF_D(pid);

	if ((flag & F_CONFIRM) || ((flag & F_CHKRTN) && retstatus)) {
		char ch;
		int status = 0;

		if (pills_on() && msgcolor) {
			/* Curses is suspended here: draw the message pill with escapes */
			short fg, bg;

			pair_content(C_MSG, &fg, &bg);
			dprintf(STDOUT_FILENO, "\n\033[38;5;%dm%s" PILL_L "\033[7m%s\033[27m" PILL_R "\033[0m",
				fg, at256 ? "\033[48;5;256m" : "", messages[MSG_ENTER] + 1);
		} else
			status = write(STDOUT_FILENO, messages[MSG_ENTER], xstrlen(messages[MSG_ENTER]));
		(void)status;
		while ((read(STDIN_FILENO, &ch, 1) > 0) && (ch != '\n'));
		/* Leave nothing for the next program run on this screen, e.g. an inline fzf */
		status = write(STDOUT_FILENO, "\033[H\033[2J", 7);
		(void)status;
	}

	if (flag & F_NORMAL)
		refresh();

	free(cmd);
	return retstatus;
}

/* Access the global system environment variables */
extern char **environ; // NOLINT

static int spawn_redirected(char *file, char *const argv[], int inputfd, int outputfd, pid_t *pid)
{
	posix_spawn_file_actions_t actions;
	int spawn_status = posix_spawn_file_actions_init(&actions);

	if (spawn_status != 0)
		return spawn_status;

	spawn_status = posix_spawn_file_actions_addclose(&actions, inputfd);
	if (spawn_status == 0)
		spawn_status = posix_spawn_file_actions_adddup2(&actions, outputfd, STDOUT_FILENO);
	if (spawn_status == 0)
		spawn_status = posix_spawn_file_actions_adddup2(&actions, outputfd, STDERR_FILENO);
	if (spawn_status == 0)
		spawn_status = posix_spawn_file_actions_addclose(&actions, outputfd);
	if (spawn_status == 0)
		spawn_status = posix_spawnp(pid, file, &actions, NULL, argv, environ);

	posix_spawn_file_actions_destroy(&actions);
	return spawn_status;
}

/* Image in the preview pane: kitty graphics written past curses by chafa */
static char imgpath[PATH_MAX];
static int imgcol, imgw, imgh; /* Pane: 1-based column, cells */
static bool imgpending, imgshown, imgkitty; /* pending: wanted, not yet drawn */

/* The running chafa: its output pipe (-1 if none) and what was read so far */
static int imgfd = -1;
static pid_t imgpid;
static char *imgbuf;
static size_t imglen, imgcap;
static char convtmp[PATH_MAX]; /* Folder of JPEGs made from RAW and the like while chafa runs */
static time_t imgmtime; /* Of the file in imgpath, with its size */
static off_t imgbytes;

/* Thumbnails of a folder's images: a grid drawn by one script, imgpath is the folder */
#define THUMB_WIDTH 18 /* The smallest thumbnail cell */
#define THUMB_HEIGHT (THUMB_WIDTH / 3) /* A 3:2 image as chafa draws it, in cells of 1:2 */
static struct {
	int n, cols, w, h; /* n is 0 for a single image; w, h: cells, names go below h */
	int nconv; /* How many of them are converted */
	bool onscreen; /* The image shown is a grid, of this cols, w and h */
	char **path;
} thumbs;
static int thumbskip, thumbmax; /* Rows of thumbnails scrolled past, and the most there can be */

/* chafa output of the last images shown, most recent first; freed when P is off */
#define IMG_CACHE 10
#define IMG_CACHE_MAX (32 << 20) /* Longer output is not kept */
static struct imgent {
	char *path, *buf;
	size_t len;
	time_t mtime;
	off_t bytes;
	int w, h;
} imgcache[IMG_CACHE];

static void img_drop(struct imgent *e)
{
	free(e->path);
	free(e->buf);
	memset(e, 0, sizeof(*e));
}

static void img_forget(void)
{
	for (int i = 0; i < IMG_CACHE; ++i)
		img_drop(&imgcache[i]);
}

/* The entry for the queued image, moved to the front, or NULL */
static struct imgent *img_find(void)
{
	for (int i = 0; i < IMG_CACHE && imgcache[i].path; ++i) {
		struct imgent e = imgcache[i];

		if (e.mtime == imgmtime && e.bytes == imgbytes && e.w == imgw
		    && e.h == imgh && !strcmp(e.path, imgpath)) {
			memmove(imgcache + 1, imgcache, i * sizeof(e));
			imgcache[0] = e;
			return imgcache;
		}
	}
	return NULL;
}

/* Take over imgbuf as the newest entry */
static void img_keep(void)
{
	const char *env = getenv("NNN_IMGCACHE");
	/* NNN_IMGCACHE=0: run chafa every time */
	char *path = (env && !strcmp(env, "0")) || imglen > IMG_CACHE_MAX ? NULL : strdup(imgpath);
	char *fit = realloc(imgbuf, imglen);

	if (fit)
		imgbuf = fit;
	if (path) {
		img_drop(&imgcache[IMG_CACHE - 1]);
		memmove(imgcache + 1, imgcache, (IMG_CACHE - 1) * sizeof(*imgcache));
		imgcache[0] = (struct imgent){path, imgbuf, imglen, imgmtime, imgbytes, imgw, imgh};
	} else
		free(imgbuf);
	imgbuf = NULL;
}

/* Wait for chafa; TRUE if all of its output is in imgbuf */
static bool img_reap(void)
{
	int status = 0;

	close(imgfd);
	imgfd = -1;
	while (waitpid(imgpid, &status, 0) == -1 && errno == EINTR)
		;
	if (convtmp[0]) { /* The script removes it unless it was killed */
		DIR *dirp = opendir(convtmp);
		struct dirent *dp;

		while (dirp && (dp = readdir(dirp)))
			unlinkat(dirfd(dirp), dp->d_name, 0);
		if (dirp)
			closedir(dirp);
		rmdir(convtmp);
		convtmp[0] = '\0';
	}
	return !status && imglen; /* Failed or killed: it may be cut off */
}

#ifdef __APPLE__
static void kitty_shm_drop(void);
#endif

static void img_cancel(void)
{
	imgpending = FALSE;
	if (imgfd < 0)
		return;

	kill(-imgpid, SIGKILL); /* The whole group: sh leaves exiftool or sips running */
	img_reap();
	free(imgbuf);
	imgbuf = NULL;
}

static void img_clear(void)
{
#ifdef __APPLE__
	kitty_shm_drop();
#endif
	img_cancel();
	if (!imgshown)
		return;

	if (!imgkitty) /* Block characters curses does not know about */
		wredrawln(stdscr, 0, LINES);
	else
		term_write("\033_Ga=d,d=A\033\\");
	imgshown = FALSE;
}

static bool has_ext(const char *path, const char * const exts[], size_t n)
{
	const char *ext = strrchr(path, '.');

	for (size_t i = 0; ext && i < n; ++i)
		if (!strcasecmp(ext + 1, exts[i]))
			return TRUE;
	return FALSE;
}

#define HAS_EXT(path, list) has_ext(path, list, ELEMENTS(list))

static const char * const imgexts[] = {"png", "jpg", "jpeg", "gif", "webp", "tif", "tiff", "svg",
	"avif", "jxl", "qoi"};
static const char * const rawexts[] = {"arw", "cr2", "cr3", "crw", "nef", "nrw", "dng", "orf",
	"raf", "rw2", "rwl", "pef", "srw", "srf", "sr2", "3fr", "erf", "kdc", "mrw", "raw", "x3f",
	"dcr", "iiq"};

static const char * const sipsexts[] = {"heic", "heif", "bmp"}; /* For chafa with CoreGraphics, else sips */
static const char * const docexts[] = {"pdf", "epub", "azw3", "azw", "mobi"}; /* Cover or first page */
#ifdef __APPLE__
static const char * const epubexts[] = {"epub"};
/* NNN_IMAGEIO asks Quick Look for these and rawexts */
static const char * const quickexts[] = {"pdf", "epub", "heic", "heif", "svg"};
#endif
static const char * const videoexts[] = {"mp4", "mov", "mkv", "avi", "webm", "m4v", "mpg", "mpeg",
	"wmv", "flv", "3gp"}; /* A frame made by ffmpeg; not ts, that is TypeScript */

/* A folder entry shown as a thumbnail: as is_image(), but no documents */
static bool is_thumb(const char *path)
{
	return HAS_EXT(path, imgexts) || HAS_EXT(path, rawexts)
	       || HAS_EXT(path, sipsexts) || HAS_EXT(path, videoexts);
}

static bool is_image(const char *path)
{
	return isatty(STDOUT_FILENO) && (is_thumb(path) || HAS_EXT(path, docexts));
}

/*
 * $1 folder to make, $2 count, then a kind and a file for each image, then chafa and its
 * options. Kinds: i chafa reads it (linked, never written through: one that is empty is
 * treated as unreadable), r RAW (the embedded preview), v video (a frame 3 s in, else the
 * first), d a document (pdftoppm for a PDF as cropped, else calibre, then mutool), s HEIC or BMP
 * (linked if chafa reads them through CoreGraphics). Last resort for all: sips. In a grid, a file with
 * no JPEG gets a transparent pixel (QOI) to keep its cell.
 */
#define CONV_SCRIPT "d=$1 c=$2 n=$2 i=100 cg=; shift 2; e(){ [ -s \"$t\" ];}; mkdir -m700 \"$d\" || exit; " \
	"while [ $n -gt 0 ]; do m=$1 f=$2 n=$((n-1)) i=$((i+1)); shift 2; t=$d/$i.jpg; " \
	"case $m in " \
	"i) [ -s \"$f\" ] && { ln -s \"$f\" \"$t\";continue;};; " \
	"r) for s in PreviewImage JpgFromRaw; do e || exiftool -b -$s \"$f\" >\"$t\"; done;; " \
	"v) for s in 3 0; do e || " \
	"ffmpeg -y -ss $s -i \"$f\" -frames:v 1 \"$t\"; done;; " \
	"d) pdftoppm -cropbox -singlefile -jpeg \"$f\" \"$d/$i\"; e || ebook-meta \"$f\" --get-cover=\"$t\" >&2; e || mutool draw -r150 -F png -o \"$t\" \"$f\" 1; " \
	";; " \
	"s) case ${cg:=$(chafa --version 2>&1)} in *CoreGraphics*) [ -s \"$f\" ] && { ln -s \"$f\" \"$t\";continue;};; esac;; " \
	"esac; " \
	"e || sips -s format jpeg -Z 1920 \"$f\" --out \"$t\" >&2; " \
	"e || [ $c = 1 ] || printf 'qoif\\0\\0\\0\\1\\0\\0\\0\\1\\4\\0\\0\\0\\0\\0\\0\\0\\0\\1' >\"$t\"; done; " \
	"\"$@\" \"$d\"/*; r=$?; rm -rf \"$d\"; exit $r"

/* How chafa gets at a file, for the script */
static char *img_kind(const char *path)
{
	return HAS_EXT(path, rawexts) ? "r" : HAS_EXT(path, videoexts) ? "v"
	       : HAS_EXT(path, imgexts) ? "i" : HAS_EXT(path, docexts) ? "d" : "s";
}

/* Run argv with stdout on a pipe (its read end is returned, -1 on failure), stdin and stderr empty */
static int spawn_pipe(char *const argv[], pid_t *pid, bool newgroup)
{
	posix_spawn_file_actions_t actions;
	posix_spawnattr_t attr;
	int pipefd[2];

	if (pipe(pipefd))
		return -1;
	/* Both ends: a write end leaked to a child spawned meanwhile by another thread delays our EOF */
	fcntl(pipefd[0], F_SETFD, FD_CLOEXEC);
	fcntl(pipefd[1], F_SETFD, FD_CLOEXEC);
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
	posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
	posix_spawn_file_actions_adddup2(&actions, pipefd[1], STDOUT_FILENO);
	posix_spawnattr_init(&attr);
	if (newgroup) /* pgid = pid, so the whole group can be killed */
		posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);

	int err = posix_spawnp(pid, argv[0], &actions, &attr, argv, environ);

	posix_spawnattr_destroy(&attr);
	posix_spawn_file_actions_destroy(&actions);
	close(pipefd[1]);
	if (err) {
		close(pipefd[0]);
		return -1;
	}
	return pipefd[0];
}

#ifdef __APPLE__
static bool imgretry; /* The child could not draw this file: leave it to chafa's script */
#endif

/* TRUE if the terminal takes kitty graphics */
static bool kitty_term(void)
{
	const char *term = getenv("TERM_PROGRAM");

	return getenv("KITTY_WINDOW_ID")
	       || (term && (!strcmp(term, "rex") || !strcmp(term, "ghostty") || !strcmp(term, "WezTerm")));
}

#ifdef __APPLE__
/*
 * NNN_IMAGEIO=1: PNG, JPEG, HEIC, GIF, BMP, TIFF, WebP, AVIF, JXL, camera RAW, SVG, PDF, epub covers and video frames
 * are decoded by macOS in nnn run again as a child (the frameworks are not safe after a plain
 * fork), on the pipe chafa would use. nnn sends the pixels on as kitty graphics, an animated GIF's as
 * frames the terminal plays.
 */
/* Then: cell width and height in pixels, box width and height in cells, grid columns (0: one image), pane column, files */
#define KITTY_IMAGE_ARG "--kitty-image"
#define KITTY_CHUNK 3072 /* Bytes per chunk, 4096 in base64 */
#define KITTY_ANIM_ID 0x6e6e6e /* Frames are added to an image by its id */
#define KITTY_ANIM_MAX (128 << 20) /* A GIF with more pixel bytes than this stays still */
#define KITTY_ANIM_DIRECT (16 << 20) /* and less without shared memory, as over SSH */

/* What the child writes for each image, its pixels following; chafa output never starts with a NUL */
#define KITTY_MAGIC "\0img"

struct kitty_rec {
	char magic[4];
	int row, col; /* Where to draw it, row 0 for where the cursor is */
	size_t len;
	char keys[96];
};

/* Shared memory named for the last images sent: the terminal removes what it reads */
static uint_t shmfirst, shmnext;

static void kitty_shm_name(char *name, size_t size, uint_t seq)
{
	snprintf(name, size, "/nnn.%d.%u", (int)getpid(), seq);
}

static void kitty_shm_drop(void)
{
	char name[32];

	for (; shmfirst != shmnext; ++shmfirst) {
		kitty_shm_name(name, sizeof(name), shmfirst);
		shm_unlink(name);
	}
}

static void kitty_base64(const uint8_t *p, size_t n, char *out)
{
	static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

	for (size_t i = 0; i < n; i += 3) {
		uint32_t v = (uint32_t)p[i] << 16 | (i + 1 < n ? p[i + 1] << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);

		*out++ = b64[v >> 18];
		*out++ = b64[v >> 12 & 63];
		*out++ = i + 1 < n ? b64[v >> 6 & 63] : '=';
		*out++ = i + 2 < n ? b64[v & 63] : '=';
	}
	*out = '\0';
}

/* The pixels as shared memory only the name of which is sent; FALSE if it cannot be made */
static bool kitty_send_shm(const char *data, size_t len, const char *keys)
{
	char name[32], b64[48], seq[192];

	kitty_shm_name(name, sizeof(name), shmnext++); /* A leftover of this name must not stop the next */

	int fd = shm_open(name, O_CREAT | O_EXCL | O_RDWR, 0600);

	if (fd < 0)
		return FALSE;

	void *mem = !ftruncate(fd, len) ? mmap(NULL, len, PROT_WRITE, MAP_SHARED, fd, 0) : MAP_FAILED;

	close(fd);
	if (mem == MAP_FAILED) {
		shm_unlink(name);
		return FALSE;
	}
	memcpy(mem, data, len);
	munmap(mem, len);
	kitty_base64((const uint8_t *)name, strlen(name), b64);
	snprintf(seq, sizeof(seq), "\033_G%s,t=s,S=%zu;%s\033\\", keys, len, b64);
	term_write(seq);
	return TRUE;
}

/* The pixels in the escape sequences themselves, for a terminal on another machine */
static void kitty_send(const char *data, size_t len, const char *keys)
{
	char out[KITTY_CHUNK / 3 * 4 + 1], seq[128];

	const char *more = strncmp(keys, "a=f", 3) ? "" : "a=f,q=2,"; /* A frame's later chunks say so */

	if (!len) { /* A command with no pixels */
		snprintf(seq, sizeof(seq), "\033_G%s\033\\", keys);
		term_write(seq);
	}
	for (size_t off = 0; off < len; off += KITTY_CHUNK) {
		size_t n = MIN(len - off, KITTY_CHUNK);

		snprintf(seq, sizeof(seq), "\033_G%s%sm=%d;", off ? more : keys, off ? "" : ",", off + n < len);
		term_write(seq);
		kitty_base64((const uint8_t *)data + off, n, out);
		term_write(out);
		term_write("\033\\");
	}
}

/* Shared memory where the terminal is known to read it and is here */
static bool kitty_shared(void)
{
	const char *term = getenv("TERM_PROGRAM");

	return !getenv("SSH_CONNECTION") && !getenv("SSH_TTY") && kitty_term()
	       && !(term && !strcmp(term, "WezTerm")); /* Not tried there */
}

/* Draw what the child wrote */
static void kitty_show(const char *buf, size_t len)
{
	const bool shm = kitty_shared();
	struct kitty_rec rec;

	kitty_shm_drop();
	for (size_t off = 0; off + sizeof(rec) <= len; off += rec.len) {
		memcpy(&rec, buf + off, sizeof(rec));
		off += sizeof(rec);
		if (rec.len > len - off)
			return;
		if (rec.row) {
			char seq[32];

			snprintf(seq, sizeof(seq), "\033[%d;%dH", rec.row, rec.col);
			term_write(seq);
		}
		if (!shm || !rec.len || !kitty_send_shm(buf + off, rec.len, rec.keys))
			kitty_send(buf + off, rec.len, rec.keys);
	}
}

/* The longest side of the image scaled into pw x ph pixels as displayed, or of the pane if unknown */
static int kitty_fit(CGImageSourceRef src, int pw, int ph)
{
	CFDictionaryRef props = CGImageSourceCopyPropertiesAtIndex(src, 0, NULL);
	const CFStringRef names[] = {kCGImagePropertyPixelWidth, kCGImagePropertyPixelHeight,
				     kCGImagePropertyOrientation};
	int v[] = {0, 0, 1};

	for (size_t i = 0; props && i < ELEMENTS(names); ++i) {
		CFNumberRef n = CFDictionaryGetValue(props, names[i]);

		if (n)
			CFNumberGetValue(n, kCFNumberIntType, &v[i]);
	}
	if (v[0] <= 0 || v[1] <= 0)
		return MAX(pw, ph);

	const bool turned = v[2] > 4; /* EXIF orientations 5 to 8 swap the sides */
	const int w = v[turned], h = v[!turned], side = MAX(w, h);

	/* Scale by the tighter side, rounding up */
	return (int64_t)pw * h < (int64_t)ph * w ? (int)(((int64_t)side * pw + w - 1) / w)
						 : (int)(((int64_t)side * ph + h - 1) / h);
}

/* Image i, no larger than it is shown in pw x ph pixels, upright */
static CGImageRef kitty_decode(CGImageSourceRef src, size_t i, int pw, int ph)
{
	const int max = kitty_fit(src, pw, ph);
	const void *keys[] = {kCGImageSourceCreateThumbnailFromImageAlways,
			      kCGImageSourceCreateThumbnailWithTransform, kCGImageSourceThumbnailMaxPixelSize};
	const void *vals[] = {kCFBooleanTrue, kCFBooleanTrue, CFNumberCreate(NULL, kCFNumberIntType, &max)};
	CFDictionaryRef opts = CFDictionaryCreate(NULL, keys, vals, ELEMENTS(keys), &kCFTypeDictionaryKeyCallBacks,
						  &kCFTypeDictionaryValueCallBacks);

	CGImageRef img = CGImageSourceCreateThumbnailAtIndex(src, i, opts);

	CFRelease(opts);
	CFRelease(vals[2]);
	return img;
}

/* A frame of a video as JPEG, 3 s in, else the first */
static CGImageSourceRef kitty_frame(char *path)
{
	static char *const starts[] = {"3", "0"};
	CFMutableDataRef data = CFDataCreateMutable(NULL, 0);

	for (size_t i = 0; i < ELEMENTS(starts) && !CFDataGetLength(data); ++i) {
		char *const argv[] = {"ffmpeg", "-v", "error", "-ss", starts[i], "-i", path, "-frames:v", "1",
				      "-f", "image2pipe", "-c:v", "mjpeg", "-", NULL};
		uint8_t buf[1 << 16];
		pid_t pid;
		ssize_t n;
		int fd = spawn_pipe(argv, &pid, FALSE);

		if (fd < 0)
			return NULL;
		while ((n = read(fd, buf, sizeof(buf))) > 0 || (n < 0 && errno == EINTR))
			if (n > 0)
				CFDataAppendBytes(data, buf, n);
		close(fd);
		waitpid(pid, NULL, 0);
	}
	return CFDataGetLength(data) ? CGImageSourceCreateWithData(data, NULL) : NULL;
}

/* The Objective-C runtime, declared here: its headers would take names such as id */
extern void *objc_getClass(const char *name);
extern void *sel_registerName(const char *name);
extern void objc_msgSend(void);

/* Quick Look's picture of a file, fitted in pw x ph pixels, or NULL */
static CGImageRef kitty_quick(CFURLRef url, int pw, int ph)
{
	void *(*alloc)(void *, void *) = (void *(*)(void *, void *))objc_msgSend;
	void *(*init)(void *, void *, CFURLRef, CGSize, CGFloat, unsigned long) =
		(void *(*)(void *, void *, CFURLRef, CGSize, CGFloat, unsigned long))objc_msgSend;
	void (*generate)(void *, void *, void *, void (^)(void *, void *)) =
		(void (*)(void *, void *, void *, void (^)(void *, void *)))objc_msgSend;
	/* RAW gets nothing for more than the preview inside it (1616 px from a Sony); the terminal enlarges */
	const CGSize box = CGSizeMake(MIN(pw, 1600), MIN(ph, 1600));
	/* 4: a real thumbnail, not the file type's icon */
	void *req = init(alloc(objc_getClass("QLThumbnailGenerationRequest"), sel_registerName("alloc")),
			 sel_registerName("initWithFileAtURL:size:scale:representationTypes:"),
			 url, box, 1, 4);
	void *gen = alloc(objc_getClass("QLThumbnailGenerator"), sel_registerName("sharedGenerator"));
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	__block CGImageRef img = NULL;

	generate(gen, sel_registerName("generateBestRepresentationForRequest:completionHandler:"), req,
		 ^(void *rep, void *err) {
			(void)err;
			if (rep)
				img = CGImageRetain((CGImageRef)alloc(rep, sel_registerName("CGImage")));
			dispatch_semaphore_signal(done);
		 });
	return dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) ? NULL : img;
}

struct tile {
	char *path;
	int pw, ph; /* The box to fit, in pixels */
	uint8_t *px; /* RGBA of w x h, NULL if it failed */
	size_t w, h;
};

/* The RGBA pixels of img, NULL on failure */
static uint8_t *kitty_pixels(CGImageRef img, size_t *pw, size_t *ph)
{
	const size_t w = CGImageGetWidth(img), h = CGImageGetHeight(img);
	const size_t len = w * h * 4;
	uint8_t *px = calloc(1, len);
	CGContextRef ctx = px ? CGBitmapContextCreate(px, w, h, 8, w * 4, CGColorSpaceCreateWithName(kCGColorSpaceSRGB),
						      (uint32_t)kCGImageAlphaPremultipliedLast) : NULL;

	if (!ctx) {
		free(px);
		return NULL;
	}
	CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), img);

	for (uint8_t *p = px; p < px + len; p += 4) /* kitty wants the alpha not multiplied in */
		if (p[3] && p[3] != 255)
			for (int c = 0; c < 3; ++c)
				p[c] = (uint8_t)MIN(255, p[c] * 255 / p[3]);

	CGContextRelease(ctx);
	*pw = w;
	*ph = h;
	return px;
}

/* Decode tile i of the array; run on several threads at once */
static void kitty_render(void *tiles, size_t i)
{
	struct tile *t = (struct tile *)tiles + i;
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)t->path, strlen(t->path), FALSE);
	CGImageRef img = NULL;

	if (!url)
		return;
	/* RAW and HEIC too: it is several times faster than decoding them */
	if (HAS_EXT(t->path, quickexts) || HAS_EXT(t->path, rawexts))
		img = kitty_quick(url, t->pw, t->ph);
	else {
		CGImageSourceRef src = HAS_EXT(t->path, videoexts) ? kitty_frame(t->path)
								   : CGImageSourceCreateWithURL(url, NULL);

		if (src)
			img = kitty_decode(src, 0, t->pw, t->ph);
	}
	if (!img)
		return;

	t->px = kitty_pixels(img, &t->w, &t->h);
}

/* A record and its pixels for nnn */
static void kitty_put(struct kitty_rec *rec, const uint8_t *px)
{
	memcpy(rec->magic, KITTY_MAGIC, sizeof(rec->magic));
	fwrite(rec, sizeof(*rec), 1, stdout);
	if (rec->len)
		fwrite(px, 1, rec->len, stdout);
}

/* Milliseconds frame i of a GIF stays up; as browsers do, 100 for next to none */
static int kitty_delay(CGImageSourceRef src, size_t i)
{
	CFDictionaryRef props = CGImageSourceCopyPropertiesAtIndex(src, i, NULL);
	CFDictionaryRef gif = props ? CFDictionaryGetValue(props, kCGImagePropertyGIFDictionary) : NULL;
	CFNumberRef n = gif ? CFDictionaryGetValue(gif, kCGImagePropertyGIFUnclampedDelayTime) : NULL;
	double sec = 0;

	if (n)
		CFNumberGetValue(n, kCFNumberDoubleType, &sec);
	if (props)
		CFRelease(props);
	return sec < 0.02 ? 100 : (int)(sec * 1000);
}

/* The frames after the first of the image just sent, which the terminal then loops */
static void kitty_animate(CGImageSourceRef src, const struct tile *t)
{
	const size_t count = CGImageSourceGetCount(src);
	struct kitty_rec rec = {0};

	for (size_t i = 1; i < count; ++i) {
		CGImageRef img = kitty_decode(src, i, t->pw, t->ph);
		size_t w = 0, h = 0;
		uint8_t *px = img ? kitty_pixels(img, &w, &h) : NULL;

		if (px && w == t->w && h == t->h) {
			rec.len = w * h * 4;
			snprintf(rec.keys, sizeof(rec.keys), "a=f,i=%d,f=32,s=%zu,v=%zu,z=%d,q=2",
				 KITTY_ANIM_ID, w, h, kitty_delay(src, i));
			kitty_put(&rec, px);
		}
		free(px);
		if (img)
			CGImageRelease(img);
	}
	rec.len = 0;
	snprintf(rec.keys, sizeof(rec.keys), "a=a,i=%d,r=1,z=%d,q=2", KITTY_ANIM_ID, kitty_delay(src, 0));
	kitty_put(&rec, NULL);
	snprintf(rec.keys, sizeof(rec.keys), "a=a,i=%d,s=3,v=1,q=2", KITTY_ANIM_ID); /* Loop for ever */
	kitty_put(&rec, NULL);
}

/* The source of a GIF of one image to animate, NULL to leave it still */
static CGImageSourceRef kitty_moving(const struct tile *t)
{
	static const char * const gifext[] = {"gif"};

	if (!HAS_EXT(t->path, gifext))
		return NULL;

	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)t->path, strlen(t->path), FALSE);
	CGImageSourceRef src = url ? CGImageSourceCreateWithURL(url, NULL) : NULL;
	const size_t count = src ? CGImageSourceGetCount(src) : 0;
	const size_t max = kitty_shared() ? KITTY_ANIM_MAX : KITTY_ANIM_DIRECT;

	return count > 1 && count <= max / (t->w * t->h * 4) ? src : NULL;
}

/* The child: argv is what follows KITTY_IMAGE_ARG */
static int kitty_image(int argc, char **argv)
{
	const int cw = atoi(argv[0]), ch = atoi(argv[1]), boxw = atoi(argv[2]), boxh = atoi(argv[3]);
	const int cols = atoi(argv[4]), left = atoi(argv[5]), n = argc - 6;
	struct tile *tiles = calloc(n, sizeof(*tiles));
	bool drawn = FALSE;
	const void *types[] = {CFSTR("public.jpeg"), CFSTR("public.png"), CFSTR("public.heic"), CFSTR("public.heif"),
			       CFSTR("com.compuserve.gif"), CFSTR("com.microsoft.bmp"), CFSTR("public.tiff"),
			       CFSTR("org.webmproject.webp"), CFSTR("public.avif"), CFSTR("public.jpeg-xl")};

	if (__builtin_available(macOS 14.2, *)) /* No other decoder sees an untrusted file */
		CGImageSourceSetAllowableTypes(CFArrayCreate(NULL, types, ELEMENTS(types), &kCFTypeArrayCallBacks));

	if (!tiles)
		return EXIT_FAILURE;
	for (int i = 0; i < n; ++i)
		tiles[i] = (struct tile){argv[6 + i], boxw * cw, boxh * ch, NULL, 0, 0};
	dispatch_apply_f(n, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), tiles, kitty_render);

	for (int i = 0; i < n; ++i) {
		const struct tile *t = tiles + i;

		if (!t->px)
			continue;

		/* Give only the side that limits the fit: the terminal keeps the aspect ratio for the other */
		const bool wide = t->w * t->ph > t->h * t->pw;
		struct kitty_rec rec = {.len = t->w * t->h * 4};
		CGImageSourceRef moving = cols ? NULL : kitty_moving(t);

		/* q=2: no replies, they would arrive as key presses */
		int used = snprintf(rec.keys, sizeof(rec.keys), "a=T,f=32,s=%zu,v=%zu,%c=%d,C=1,q=2",
				    t->w, t->h, wide ? 'c' : 'r', wide ? boxw : boxh);

		if (cols) { /* In its cell of the grid, centred and on its name */
			const int x = wide ? 0 : (t->pw - (int)(t->w * t->ph / t->h)) / 2;
			const int y = wide ? t->ph - (int)(t->h * t->pw / t->w) : 0;

			rec.row = 2 + (i / cols * (boxh + 1)) + (y / ch);
			rec.col = left + (i % cols * (boxw + 1)) + (x / cw);
			snprintf(rec.keys + used, sizeof(rec.keys) - used, ",X=%d,Y=%d", x % cw, y % ch);
		} else if (moving) {
			snprintf(rec.keys + used, sizeof(rec.keys) - used, ",i=%d", KITTY_ANIM_ID);
		}
		kitty_put(&rec, t->px);
		if (moving)
			kitty_animate(moving, t);
		drawn = TRUE;
	}
	return !fflush(stdout) && drawn ? EXIT_SUCCESS : EXIT_FAILURE;
}

/* TRUE if nnn may draw images itself; a child does the drawing */
static bool kitty_enabled(void)
{
	const char *env = getenv("NNN_IMAGEIO");

	return env && !strcmp(env, "1") && kitty_term() && !getenv("TMUX");
}

static bool kitty_reads(const char *path)
{
	static const char * const unread[] = {"qoi", "x3f"}; /* macOS cannot */

	return !HAS_EXT(path, unread) && (is_thumb(path) || HAS_EXT(path, quickexts));
}

/* TRUE if the child is to draw imgpath, or every thumbnail; else chafa does */
static bool kitty_wanted(void)
{
	bool all = kitty_enabled();

	for (int i = 0; all && i < MAX(thumbs.n, 1); ++i)
		all = kitty_reads(thumbs.n ? thumbs.path[i] : imgpath);
	return all;
}

/* Fill argv to run the child, FALSE to leave it to chafa */
static bool kitty_argv(char **a)
{
	static char self[PATH_MAX], num[6][12];
	uint32_t size = sizeof(self);
	struct winsize ws = {0};

	if (!kitty_wanted() || _NSGetExecutablePath(self, &size))
		return FALSE;

	/* Without pixel sizes, assume cells of 8x16 */
	ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws);

	const int vals[] = {ws.ws_xpixel && ws.ws_col ? ws.ws_xpixel / ws.ws_col : 8,
			    ws.ws_ypixel && ws.ws_row ? ws.ws_ypixel / ws.ws_row : 16,
			    thumbs.n ? thumbs.w : imgw, thumbs.n ? thumbs.h : imgh,
			    thumbs.n ? thumbs.cols : 0, imgcol};

	*a++ = self;
	*a++ = KITTY_IMAGE_ARG;
	for (size_t i = 0; i < ELEMENTS(vals); ++i) {
		snprintf(num[i], sizeof(num[i]), "%d", vals[i]);
		*a++ = num[i];
	}
	for (int i = 0; i < MAX(thumbs.n, 1); ++i)
		*a++ = thumbs.n ? thumbs.path[i] : imgpath;
	*a = NULL;
	return TRUE;
}
#endif

/*
 * Fill argv to draw imgpath at size, or the grid of thumbnails: chafa itself, or the
 * script if any is to be made into a JPEG first
 */
static void img_argv(char **a, const char *size)
{
	const char *ct = getenv("COLORTERM");
	char *one[] = {imgpath}, **files = thumbs.n ? thumbs.path : one;
	int n = MAX(thumbs.n, 1);
	bool conv = thumbs.n ? thumbs.nconv > 0 : *img_kind(imgpath) != 'i';
	static char num[12], grid[24], view[48];

	imgkitty = kitty_term();

#ifdef __APPLE__
	if (!imgretry && kitty_argv(a))
		return;
#endif

	if (conv) {
		static unsigned seq;
		const char *tmp = getenv("TMPDIR");

		snprintf(convtmp, sizeof(convtmp), "%s/nnn-img.%d.%u", tmp && *tmp ? tmp : "/tmp",
			 (int)getpid(), seq++);
		snprintf(num, sizeof(num), "%d", n);
		*a++ = "sh";
		*a++ = "-c";
		*a++ = CONV_SCRIPT;
		*a++ = "sh";
		*a++ = convtmp;
		*a++ = num;
		for (int i = 0; i < n; ++i) {
			*a++ = img_kind(files[i]);
			*a++ = files[i];
		}
	}

	*a++ = "chafa";
	*a++ = "-f";
	*a++ = imgkitty ? "kitty" : "symbols";
	*a++ = "-c";
	*a++ = (imgkitty || (ct && !strcmp(ct, "truecolor"))) ? "full" : "240";
	*a++ = "--relative=on";
	*a++ = "--probe=off";
	*a++ = "--polite=on";
	*a++ = "--animate=off";
	if (thumbs.n) {
		int bands = imgh / (thumbs.h + 1);

		/* chafa leaves 2 cells of each grid cell empty and puts the next one 1 after it */
		snprintf(grid, sizeof(grid), "--grid=%dx%d", thumbs.cols, bands);
		snprintf(view, sizeof(view), "--view-size=%dx%d", thumbs.cols * (thumbs.w + 2),
			 bands * (thumbs.h + 2));
		*a++ = "--align=bottom,mid"; /* On its name */
		*a++ = grid;
		*a++ = view;
	} else {
		*a++ = "-s";
		*a++ = (char *)size;
	}
	for (int i = 0; !conv && i < n; ++i)
		*a++ = files[i];
	*a = NULL;
}

/* Start chafa on imgpath; FALSE if it cannot be run */
static bool img_start(void)
{
	char size[24], **argv = malloc(((2 * thumbs.n) + 24) * sizeof(*argv));

	if (!argv)
		return FALSE;

	snprintf(size, sizeof(size), "%dx%d", imgw, imgh);
	img_argv(argv, size);

	imgfd = spawn_pipe(argv, &imgpid, TRUE);
	free(argv);
	if (imgfd < 0)
		return FALSE;

	imglen = imgcap = 0;
	return TRUE;
}

/* Replace what is in the pane with chafa output in one synchronized update */
static void img_show(const char *buf, size_t len)
{
	char seq[48];

	term_write("\033[?2026h\0337"); /* And keep the curses cursor */
	if (imgkitty)
		term_write("\033_Ga=d,d=A\033\\");
	else
		for (int row = 0; row < imgh; ++row) {
			if (thumbs.n && row % (thumbs.h + 1) == thumbs.h)
				continue; /* The names, drawn by curses */
			snprintf(seq, sizeof(seq), "\033[%d;%dH\033[%dX", row + 2, imgcol, imgw);
			term_write(seq);
		}
	snprintf(seq, sizeof(seq), "\033[2;%dH", imgcol);
	term_write(seq);

	bool count = thumbs.n && imgkitty;

#ifdef __APPLE__
	if (len > 4 && !memcmp(buf, KITTY_MAGIC, 4)) {
		kitty_show(buf, len);
		count = FALSE; /* Each image is placed on its own: none can move */
	} else
#endif
	if (thumbs.n) { /* The rows of a grid start at the left edge of the screen */
		size_t start = 0;

		snprintf(seq, sizeof(seq), "\033[%dG", imgcol);
		for (size_t i = 0; i < len; ++i)
			if (buf[i] == '\r' || buf[i] == '\n') {
				term_write_len(buf + start, i + 1 - start);
				term_write(seq);
				start = i + 1;
			}
		term_write_len(buf + start, len - start);
	} else
		term_write_len(buf, len);

	int y, x;

	getyx(curscr, y, x); /* chafa --grid saves the cursor too, over ours */
	snprintf(seq, sizeof(seq), "\0338\033[%d;%dH\033[?2026l", y + 1, x + 1);
	term_write(seq);
	imgshown = TRUE;
	thumbs.onscreen = thumbs.n > 0;

	/* chafa leaves out a grid cell it cannot draw, moving the rest; kitty images are counted */
	int drawn = 0;

	for (const char *p = buf; count && (p = memmem(p, buf + len - p, "a=T", 3)); p += 3)
		++drawn;
	if (count && drawn < thumbs.n) { /* Red, the colour of unknown files; reverse without colours */
		int attr = fcolors[C_UND] ? COLOR_PAIR(C_UND) | A_BOLD : A_REVERSE;

		attron(attr);
		mvaddnstr(xlines - 2, imgcol - 1, "some images failed, names may not match", imgw);
		attroff(attr);
		refresh();
	}
}

/*
 * Draw a pending image. Returns as soon as a key arrives, leaving chafa running
 * for the next call; redraw() kills it if the image is no longer wanted.
 */
static void img_draw(void)
{
	struct pollfd pfd[2] = {{STDIN_FILENO, POLLIN, 0}, {-1, POLLIN, 0}};

	if (!imgpending)
		return;

	if (imgfd < 0) {
		refresh();

		struct imgent *e = img_find();

		if (poll(pfd, 1, e ? 0 : 50)) /* Only scrolling past */
			return;
		if (e) {
			imgpending = FALSE;
			img_show(e->buf, e->len);
			return;
		}
#ifdef __APPLE__
		imgretry = FALSE;
#endif
		if (!img_start()) {
			img_clear();
			mvaddstr(1, imgcol - 1, "[chafa not found]");
			refresh();
			return;
		}
	}

	pfd[1].fd = imgfd;
	while (poll(pfd, 2, -1) > 0 && !pfd[0].revents) {
		if (imglen == imgcap) {
			char *tmp = realloc(imgbuf, imgcap + (1 << 20));

			if (!tmp) {
				img_clear();
				return;
			}
			imgbuf = tmp;
			imgcap += 1 << 20;
		}

		ssize_t n = read(imgfd, imgbuf + imglen, imgcap - imglen);

		if (n > 0) {
			imglen += n;
		} else if (!n) {
			bool ok = img_reap();

#ifdef __APPLE__
			struct stat sb;

			/* Not drawn: run again with chafa and its helpers, which take only files */
			if (!ok && !imgretry && !thumbs.n && kitty_wanted()
			    && !stat(imgpath, &sb) && S_ISREG(sb.st_mode)) {
				imgretry = TRUE;
				if (img_start()) {
					pfd[1].fd = imgfd;
					continue;
				}
			}
#endif
			imgpending = FALSE;
			if (ok) {
				img_show(imgbuf, imglen);
				img_keep();
			} else {
				img_clear();
				mvaddstr(1, imgcol - 1, "[no preview]");
				refresh();
				free(imgbuf);
				imgbuf = NULL;
			}
			return;
		} else if (errno != EINTR) {
			img_clear();
			return;
		}
	}
}

/* Get program name from env var, else return fallback program */
static char *xgetenv(const char * const name, char *fallback)
{
	char *value = getenv(name);

	return value && value[0] ? value : fallback;
}

/* Check if a dir exists, IS a dir, and is readable */
static bool xdiraccess(const char *path)
{
	int fd = open(path, O_RDONLY | O_DIRECTORY);

	if (fd < 0)
		return FALSE;

	return close(fd) == 0;
}

static bool plugscript(const char *plugin, uchar_t flags)
{
	mkpath(plgpath, plugin, g_buf);
	if (!access(g_buf, X_OK)) {
		spawn(g_buf, NULL, NULL, NULL, flags);
		return TRUE;
	}

	return FALSE;
}

static void spawn_sh_exec(char *cmd)
{
	spawn(utils[UTIL_SH_EXEC], cmd, NULL, NULL, F_CLI);
}

#ifndef NOX11
/* Copy last selection/toggle result to the clipboard when X11 support is enabled */
static void copytoclipboard(void)
{
	if (cfg.x11)
		plugscript(utils[UTIL_CBCP], F_NOWAIT | F_NOTRACE);
}
#endif

static void opstr(char *buf, char *op)
{
	snprintf(buf, CMD_LEN_MAX, "xargs -0 sh -c '%s \"$0\" \"$@\" . < /dev/tty' < '%s'", op, selpath);
}

static bool rmmulstr(char *buf, bool use_trash)
{
	char r = confirm_force(TRUE, use_trash);
	if (!r)
		return FALSE;

	if (!use_trash)
		snprintf(buf, CMD_LEN_MAX, "xargs -0 sh -c 'rm -%cvr -- \"$0\" \"$@\" < /dev/tty' < '%s'",
			 r, selpath);
	else
		snprintf(buf, CMD_LEN_MAX, "xargs -0 %s < '%s'",
			 trashcmd, selpath);

	return TRUE;
}

/* Returns TRUE if file is removed, else FALSE */
static bool xrm(char * const fpath, bool use_trash)
{
	char r = confirm_force(FALSE, use_trash);
	if (!r)
		return FALSE;

	if (!use_trash) {
		char rm_opts[5] = "-vr\0";

		rm_opts[3] = r;
		spawn("rm", rm_opts, "--", fpath, F_QUIET);
	} else
		spawn(trashcmd, fpath, NULL, NULL, F_QUIET | F_MULTI);

	if (access(fpath, F_OK) == -1) /* File is removed */
		return TRUE;

	printmsg(use_trash ? "Trash failed!" : "Delete failed!");
	return FALSE;
}

static void xrmfromsel(char *path, char *fpath)
{
#ifndef NOX11
	bool selected = TRUE;
#endif

	if ((pdents[cur].flags & DIR_OR_DIRLNK) && scanselforpath(fpath, FALSE))
		clearselection();
	else if (pdents[cur].flags & FILE_SELECTED) {
		--nselected;
		rmfromselbuf(mkpath(path, pdents[cur].name, g_sel));
	}
#ifndef NOX11
	else
		selected = FALSE;

	if (selected)
		copytoclipboard();
#endif
}

static bool cpmv_rename(int choice, const char *path)
{
	int fd;
	ssize_t path_esc_ret;
	uint_t count = 0, lines = 0;
	bool ret = FALSE;
	char *path_escp;
	char *cmd = (choice == 'c' ? cp : mv);
	char path_esc[(PATH_MAX << 2) + 3];
	char buf[sizeof(patterns[P_CPMVRNM]) + (MAX(sizeof(cp), sizeof(mv))) + (PATH_MAX * 5)];
	size_t path_esc_size = sizeof(path_esc);

	fd = create_tmp_file();
	if (fd == -1)
		return ret;

	/* selsafe() returned TRUE for this to be called */
	if (!selbufpos) {
		snprintf(buf, sizeof(buf), "tr '\\0' '\\n' < '%s' > '%s'", selpath, g_tmpfpath);
		spawn_sh_exec(buf);

		count = entries_in_file(fd, buf, sizeof(buf), NEWLINE_CHAR);
		/* External selections may not end with a NUL, so tr leaves the last
		 * path without a newline and entries_in_file() does not count it.
		 */
		if (lseek(fd, -1, SEEK_END) != -1) {
			if (read(fd, buf, 1) != 1)
				goto finish;
			if (buf[0] != NEWLINE_CHAR) {
				if (write(fd, NEWLINE, 1) != 1)
					goto finish;
				++count;
			}
		}
		if (!count)
			goto finish;
	} else
		seltofile(fd, &count, NEWLINE);

	close(fd);

	snprintf(buf, sizeof(buf), patterns[P_CPMVFMT], g_tmpfpath);
	spawn_sh_exec(buf);

	spawn((cfg.waitedit ? enveditor : editor), g_tmpfpath, NULL, NULL, F_CLI);

	fd = open(g_tmpfpath, O_RDONLY);
	if (fd == -1)
		goto finish;

	lines = entries_in_file(fd, buf, sizeof(buf), NEWLINE_CHAR);
	DPRINTF_U(count);
	DPRINTF_U(lines);
	if (!lines || (2 * count != lines)) {
		DPRINTF_S("num mismatch");
		goto finish;
	}

	/* Escape for insertion inside an existing single-quoted shell string. */
	path_escp = path_esc;
	path_esc_ret = shell_escape(&path_escp, &path_esc_size, path);
	if (path_esc_ret < 2)
		goto finish;

	/* Strip outer quotes from shell_escape(), keep interior quote breaks (e.g. '\'''). */
	path_esc[path_esc_ret - 1] = '\0';
	memmove(path_esc, path_esc + 1, path_esc_ret - 1);

	snprintf(buf, sizeof(buf), patterns[P_CPMVRNM], path_esc, g_tmpfpath, cmd);
	if (!spawn(utils[UTIL_SH_EXEC], buf, NULL, NULL, F_CLI | F_CHKRTN))
		ret = TRUE;
finish:
	if (fd >= 0)
		close(fd);

	return ret;
}

/* Scroll indicators: nerd font carets or ASCII */
#ifdef NERD
#define FW_UP    "\xef\x83\x98" /* U+F0D8 nf-fa-caret_up */
#define FW_DOWN  "\xef\x83\x97" /* U+F0D7 nf-fa-caret_down */
#define FW_LEFT  "\xef\x83\x99" /* U+F0D9 nf-fa-caret_left */
#define FW_RIGHT "\xef\x83\x9a" /* U+F0DA nf-fa-caret_right */
#else
#define FW_UP    "^"
#define FW_DOWN  "v"
#define FW_LEFT  "<"
#define FW_RIGHT ">"
#endif
static bool fw_confirm; /* Enter confirms (returns TRUE); q/Esc returns FALSE */

static bool cpmvrm_selection(enum action sel, char *path)
{
	int r;

	if ((sel == SEL_CP || sel == SEL_MV) && isselfileempty()) {
		static const char empty_sel_help[] =
			"Space selects files, then p copies (v moves) them here.\n"
			"\n"
			"Press Enter to start editing a blank path list (q/Esc cancels).\n"
			"Add paths, one per line, save, and the copy/move runs.\n"
			"Leave the file empty (or don't save) to cancel.\n";

		fw_confirm = TRUE;
		fw_title = (sel == SEL_CP) ? "Copy: nothing selected" : "Move: nothing selected";
		r = show_content_in_floating_window((char *)empty_sel_help,
						   xstrlen(empty_sel_help), NULL, FALSE);
		fw_confirm = FALSE;
		fw_title = NULL;
		if (!r) {
			cancelled();
			return FALSE;
		}
		editselection(TRUE);
	}

	if (isselfileempty()) {
		if (nselected)
			clearselection();
		printmsg(messages[MSG_0_SELECTED]);
		return FALSE;
	}

	if (!selsafe())
		return FALSE;

	switch (sel) {
	case SEL_CP:
		opstr(g_buf, cp);
		break;
	case SEL_MV:
		opstr(g_buf, mv);
		break;
	case SEL_CPMVAS:
		r = get_input_in(messages[MSG_CP_MV_AS], "cm");
		if (r == ESC) {
			cancelled();
			return FALSE;
		}

		if (!cpmv_rename(r, path)) {
			printmsg(messages[MSG_FAILED]);
			return FALSE;
		}
		break;
	default: /* SEL_TRASH, SEL_RM_RF */
		if (!rmmulstr(g_buf, trashcmd && (sel == SEL_TRASH))) {
			printmsg(messages[MSG_CANCEL]);
			return FALSE;
		}
	}

	if (sel != SEL_CPMVAS) {
		bool del = sel == SEL_TRASH || sel == SEL_RM_RF;

		if (spawn(utils[UTIL_SH_EXEC], g_buf, NULL, NULL, del ? F_QUIET | F_MULTI : F_CLI | F_CHKRTN)) {
			printmsg(!del ? messages[MSG_FAILED]
				 : sel == SEL_TRASH && trashcmd ? "Trash failed!" : "Delete failed!");
			return FALSE;
		}
	}

	/* Clear selection */
	clearselection();

	return TRUE;
}

#ifndef NOBATCH
static bool batch_rename(int scope)
{
	int fd1, fd2;
	uint_t count = 0, lines = 0;
	bool dir = FALSE, ret = FALSE;
	char foriginal[TMP_LEN_MAX] = {0};
	static const char batchrenamecmd[] = "paste -d'\n' '%s' '%s' | "SED" 'N; /^\\(.*\\)\\n\\1$/!p;d' | "
					     "tr '\n' '\\0' | xargs -0 -n2 sh -c 'mv -i -- \"$0\" \"$@\" <"
					     " /dev/tty'";
	char buf[sizeof(batchrenamecmd) + (PATH_MAX << 1)];
	if (scope == 'c') { /* Rename entries in current dir */
		selbufpos = 0;
		dir = TRUE;
	}

	fd1 = create_tmp_file();
	if (fd1 == -1)
		return ret;

	xstrsncpy(foriginal, g_tmpfpath, xstrlen(g_tmpfpath) + 1);

	fd2 = create_tmp_file();
	if (fd2 == -1) {
		unlink(foriginal);
		close(fd1);
		return ret;
	}

	if (dir)
		for (int i = 0; i < ndents; ++i)
			appendfpath(pdents[i].name, NAME_MAX);

	seltofile(fd1, &count, NEWLINE);
	seltofile(fd2, NULL, NEWLINE);
	close(fd2);

	if (dir) /* Don't retain dir entries in selection */
		selbufpos = 0;

	spawn((cfg.waitedit ? enveditor : editor), g_tmpfpath, NULL, NULL, F_CLI);

	/* Reopen file descriptor to get updated contents */
	fd2 = open(g_tmpfpath, O_RDONLY);
	if (fd2 == -1)
		goto finish;

	lines = entries_in_file(fd2, buf, sizeof(buf), NEWLINE_CHAR);
	DPRINTF_U(count);
	DPRINTF_U(lines);
	if (!lines || (count != lines)) {
		DPRINTF_S("cannot delete files");
		goto finish;
	}

	snprintf(buf, sizeof(buf), batchrenamecmd, foriginal, g_tmpfpath);
	spawn_sh_exec(buf);
	ret = TRUE;

finish:
	if (fd1 >= 0)
		close(fd1);
	unlink(foriginal);

	if (fd2 >= 0)
		close(fd2);
	unlink(g_tmpfpath);

	return ret;
}
#endif

static char *get_archive_cmd(const char *archive)
{
	uchar_t i = 3;

	if (!g_state.usebsdtar && getutil(utils[UTIL_ATOOL]))
		i = 0;
	else if (getutil(utils[UTIL_BSDTAR]))
		i = 1;
	else if (is_suffix(archive, ".zip"))
		i = 2;
	// else tar

	return archive_cmd[i];
}

/* Check if p (an absolute path) is one of the selected paths */
static bool sel_has_path(const char *p)
{
	char *psel = pselbuf;
	size_t pos = 0, len;

	while (pos < selbufpos) {
		if (xstrcmp(psel, p) == 0)
			return TRUE;

		len = xstrlen(psel) + 1;
		pos += len;
		psel += len;
	}

	return FALSE;
}

/* Check if all the selected paths are within dir (used to archive with paths relative to cwd) */
static bool sel_paths_in_dir(const char *dir)
{
	size_t dirlen = xstrlen(dir);
	bool isroot = (dirlen == 1); /* dir is "/" */
	char *psel = pselbuf;
	size_t pos = 0, len;

	if (!selbufpos)
		return FALSE;

	while (pos < selbufpos) {
		len = xstrlen(psel);

		if ((len <= dirlen) || !is_prefix(psel, dir, dirlen) || (!isroot && psel[dirlen] != '/'))
			return FALSE;

		pos += len + 1;
		psel += len + 1;
	}

	return TRUE;
}

static void archive_selection(const char *cmd, const char *archive, const char *path, bool relative)
{
	size_t archive_esc_size = 0;
	size_t selpath_esc_size = 0;
	size_t path_esc_size = 0;
	char *archive_esc = NULL;
	char *selpath_esc = NULL;
	char *path_esc = NULL;
	size_t len;
	char *buf = NULL;
	int fd = -1;

	if (relative) {
		size_t dirlen = xstrlen(path) + (xstrcmp(path, "/") ? 1 : 0); /* skip the trailing / too */
		size_t lastpos = selbufpos - 1, pos = 0, plen;
		char *psel = pselbuf;

		fd = create_tmp_file();
		if (fd == -1) {
			printwarn(NULL);
			return;
		}

		while (pos <= lastpos) {
			plen = xstrlen(psel);

			if (write(fd, psel + dirlen, plen - dirlen) != (ssize_t)(plen - dirlen)) {
				DPRINTF_S(strerror(errno));
				printwarn(NULL);
				close(fd);
				unlink(g_tmpfpath);
				return;
			}

			pos += plen;
			if (pos <= lastpos) {
				if (write(fd, "", 1) != 1) {
					DPRINTF_S(strerror(errno));
					printwarn(NULL);
					close(fd);
					unlink(g_tmpfpath);
					return;
				}
				psel += plen + 1;
			}
			++pos;
		}

		close(fd);
	}

	if (shell_escape(&archive_esc, &archive_esc_size, archive) < 0
	    || shell_escape(&selpath_esc, &selpath_esc_size, relative ? g_tmpfpath : selpath) < 0
	    || (relative && shell_escape(&path_esc, &path_esc_size, path) < 0)) {
		DPRINTF_S(strerror(errno));
		printwarn(NULL);
		goto cleanup;
	}

	if (relative) {
		len = xstrlen("cd  && xargs -0   < ") + xstrlen(path_esc) + xstrlen(cmd)
		      + xstrlen(archive_esc) + xstrlen(selpath_esc) + 1;
		buf = malloc(len);
		if (!buf) {
			DPRINTF_S(strerror(errno));
			printwarn(NULL);
			goto cleanup;
		}

		snprintf(buf, len, "cd %s && xargs -0 %s %s < %s", path_esc, cmd, archive_esc, selpath_esc);
	} else {
		len = xstrlen(patterns[P_ARCHIVE_CMD]) + xstrlen(cmd) + xstrlen(archive_esc) + xstrlen(selpath_esc) + 1;
		buf = malloc(len);
		if (!buf) {
			DPRINTF_S(strerror(errno));
			printwarn(NULL);
			goto cleanup;
		}

		snprintf(buf, len, patterns[P_ARCHIVE_CMD], cmd, archive_esc, selpath_esc);
	}

	spawn(utils[UTIL_SH_EXEC], buf, NULL, NULL, archiveflags);

cleanup:
	if (relative)
		unlink(g_tmpfpath);
	free(buf);
	free(archive_esc);
	free(selpath_esc);
	free(path_esc);
}

static void write_lastdir(const char *curpath, const char *outfile)
{
	bool use_g_buf = false, ok = false;
	if (!outfile) {
		mkpath(cfgpath, ".lastd", g_buf);
		use_g_buf = true;
	}
	else
		use_g_buf = convert_tilde(outfile, g_buf);

	int fd = open(use_g_buf ? g_buf : outfile,
			O_CREAT | O_WRONLY | O_TRUNC, S_IWUSR | S_IRUSR);
	if (fd >= 0) {
		char *bufptr = g_buf;
		size_t buflen = sizeof(g_buf) - 3;

		*bufptr++ = 'c';
		*bufptr++ = 'd';
		*bufptr++ = ' ';
		*bufptr = '\0';

		ssize_t l = shell_escape(&bufptr, &buflen, curpath);
		ok = l >= 0 && write(fd, g_buf, l + 3) == l + 3;
		close(fd);
	}
	if (!ok)
		errexit();
}

/*
 * We assume none of the strings are NULL.
 *
 * Let's have the logic to sort numeric names in numeric order.
 * E.g., the order '1, 10, 2' doesn't make sense to human eyes.
 *
 * If the absolute numeric values are same, we fallback to alphasort.
 */
static int xstricmp(const char * const s1, const char * const s2)
{
	char *p1, *p2;

	long long v1 = strtoll(s1, &p1, 10);
	long long v2 = strtoll(s2, &p2, 10);

	/* Check if at least 1 string is numeric */
	if (s1 != p1 || s2 != p2) {
		/* Handle both pure numeric */
		if (s1 != p1 && s2 != p2) {
			if (v2 > v1)
				return -1;

			if (v1 > v2)
				return 1;
		}

		/* Only first string non-numeric */
		if (s1 == p1)
			return 1;

		/* Only second string non-numeric */
		if (s2 == p2)
			return -1;
	}

	/* Handle 1. all non-numeric and 2. both same numeric value cases */
#ifndef NOLC
	return strcoll(s1, s2);
#else
	return strcasecmp(s1, s2);
#endif
}

/*
 * Version comparison
 *
 * The code for version compare is a modified version of the GLIBC
 * and uClibc implementation of strverscmp(). The source is here:
 * https://elixir.bootlin.com/uclibc-ng/latest/source/libc/string/strverscmp.c
 */

/*
 * Compare S1 and S2 as strings holding indices/version numbers,
 * returning less than, equal to or greater than zero if S1 is less than,
 * equal to or greater than S2 (for more info, see the texinfo doc).
 *
 * Ignores case.
 */
static int xstrverscasecmp(const char * const s1, const char * const s2)
{
	const uchar_t *p1 = (const uchar_t *)s1;
	const uchar_t *p2 = (const uchar_t *)s2;
	int state, diff;
	uchar_t c1, c2;

	/*
	 * Symbol(s)    0       [1-9]   others
	 * Transition   (10) 0  (01) d  (00) x
	 */
	static const uint8_t next_state[] = {
		/* state    x    d    0  */
		/* S_N */  S_N, S_I, S_Z,
		/* S_I */  S_N, S_I, S_I,
		/* S_F */  S_N, S_F, S_F,
		/* S_Z */  S_N, S_F, S_Z
	};

	alignas(max_align_t) static const int8_t result_type[] = {
		/* state   x/x  x/d  x/0  d/x  d/d  d/0  0/x  0/d  0/0  */

		/* S_N */  VCMP, VCMP, VCMP, VCMP, VLEN, VCMP, VCMP, VCMP, VCMP,
		/* S_I */  VCMP,   -1,   -1,    1, VLEN, VLEN,    1, VLEN, VLEN,
		/* S_F */  VCMP, VCMP, VCMP, VCMP, VCMP, VCMP, VCMP, VCMP, VCMP,
		/* S_Z */  VCMP,    1,    1,   -1, VCMP, VCMP,   -1, VCMP, VCMP
	};

	if (p1 == p2)
		return 0;

	c1 = TOUPPER(*p1);
	++p1;
	c2 = TOUPPER(*p2);
	++p2;

	/* Hint: '0' is a digit too.  */
	state = S_N + ((c1 == '0') + (xisdigit(c1) != 0));

	while ((diff = c1 - c2) == 0) {
		if (c1 == '\0')
			return diff;

		state = next_state[state];
		c1 = TOUPPER(*p1);
		++p1;
		c2 = TOUPPER(*p2);
		++p2;
		state += (c1 == '0') + (xisdigit(c1) != 0);
	}

	state = result_type[state * 3 + (((c2 == '0') + (xisdigit(c2) != 0)))]; // NOLINT

	switch (state) {
	case VCMP:
		return diff;
	case VLEN:
		while (xisdigit(*p1++))
			if (!xisdigit(*p2++))
				return 1;
		return xisdigit(*p2) ? -1 : diff;
	default:
		return state;
	}
}

static int (*namecmpfn)(const char * const s1, const char * const s2) = &xstricmp;

static char * (*fnstrstr)(const char *haystack, const char *needle) = &strcasestr;
#ifdef PCRE2
static int pcre2flags = PCRE2_NO_AUTO_CAPTURE | PCRE2_EXTENDED | PCRE2_CASELESS | PCRE2_UTF;
#else
static int regflags = REG_NOSUB | REG_EXTENDED | REG_ICASE;
#endif

#ifdef PCRE2
static int setfilter(pcre2_code **pcre2x, const char *filter)
{
	int errcode;
	PCRE2_SIZE erroffset;

	*pcre2x = pcre2_compile((PCRE2_SPTR)filter, PCRE2_ZERO_TERMINATED, pcre2flags, &errcode, &erroffset, NULL);
	return *pcre2x ? 0 : -1;
}
#else
static int setfilter(regex_t *regex, const char *filter)
{
	return regcomp(regex, filter, regflags);
}
#endif

/* Normalize space, underscore, and hyphen to the same character for fuzzy matching */
static inline wchar_t normalize_char(wchar_t c)
{
	if (c == L' ' || c == L'_' || c == L'-')
		return L' ';
	return c;
}

enum { WCS_ERROR = -1, WCS_FILTER_EMPTY = 0, WCS_OK = 1 };

/*
 * Shared by the fuzzy matchers: converts filter/fname to wide character
 * strings and lowercases both when matching is case-insensitive.
 */
static int wcs_prep_filter(const char *filter, const char *fname, wchar_t *filter_wcs, wchar_t *fname_wcs,
			    size_t *filter_len, size_t *fname_len)
{
	*filter_len = mbstowcs(filter_wcs, filter, NAME_MAX - 1);
	if (*filter_len == (size_t)-1)
		return WCS_ERROR;
	filter_wcs[*filter_len] = L'\0';

	if (!*filter_len)
		return WCS_FILTER_EMPTY;

	*fname_len = mbstowcs(fname_wcs, fname, NAME_MAX - 1);
	if (*fname_len == (size_t)-1)
		return WCS_ERROR;
	fname_wcs[*fname_len] = L'\0';

	/* Convert to lowercase if case-insensitive matching */
	if (fnstrstr == &strcasestr) {
		for (size_t i = 0; i < *filter_len; ++i)
			filter_wcs[i] = towlower(filter_wcs[i]);
		for (size_t i = 0; i < *fname_len; ++i)
			fname_wcs[i] = towlower(fname_wcs[i]);
	}

	return WCS_OK;
}

/*
 * Fuzzy match: check if all characters in filter appear in order in fname
 * Case-sensitivity is controlled by fnstrstr function pointer
 * Supports wide characters and Unicode
 */
static int fuzzy_match(const char *filter, const char *fname)
{
	wchar_t filter_wcs[NAME_MAX], fname_wcs[NAME_MAX];
	wchar_t *f, *n;
	size_t filter_len, fname_len;
	int r = wcs_prep_filter(filter, fname, filter_wcs, fname_wcs, &filter_len, &fname_len);

	if (r != WCS_OK)
		return r == WCS_FILTER_EMPTY;

	f = filter_wcs;
	n = fname_wcs;

	/* Match characters in order */
	while (*f && *n) {
		if (normalize_char(*f) == normalize_char(*n))
			++f;
		++n;
	}

	return !*f;
}

static int visible_re(const fltrexp_t *fltrexp, const char *fname)
{
#ifdef PCRE2
	int r = 0;
	pcre2_match_data *match_data = pcre2_match_data_create_from_pattern(fltrexp->pcre2x, NULL);

	if (match_data) {
		r = pcre2_match(fltrexp->pcre2x, (PCRE2_SPTR)fname, xstrlen(fname), 0, 0, match_data, NULL);
		pcre2_match_data_free(match_data);
	}

	return r > 0;
#else
	return regexec(fltrexp->regex, fname, 0, NULL, 0) == 0;
#endif
}

static int visible_str(const fltrexp_t *fltrexp, const char *fname)
{
	return fnstrstr(fname, fltrexp->str) != NULL;
}

#ifdef DIM_FILTERED
/*
 * Get match positions for fuzzy matching
 * Populates matched array with 1 for matched bytes, 0 otherwise
 */
static void fuzzy_match_positions(const char *filter, const char *fname, uchar_t *matched)
{
	wchar_t filter_wcs[NAME_MAX], fname_wcs[NAME_MAX];
	size_t filter_len, fname_len;
	size_t f_idx, n_idx;

	/* Clear matched array */
	memset(matched, 0, NAME_MAX);

	if (wcs_prep_filter(filter, fname, filter_wcs, fname_wcs, &filter_len, &fname_len) != WCS_OK)
		return;

	f_idx = 0;
	n_idx = 0;

	/* Match characters in order and mark them */
	while (f_idx < filter_len && n_idx < fname_len) {
		if (normalize_char(filter_wcs[f_idx]) == normalize_char(fname_wcs[n_idx])) {
			/* Mark this wide character position as matched */
			matched[n_idx] = 1;
			++f_idx;
		}
		++n_idx;
	}
}

/*
 * Get match positions for string matching (substring)
 * Populates matched array with 1 for matched bytes, 0 otherwise
 */
static void string_match_positions(const char *filter, const char *fname, uchar_t *matched)
{
	const char *pos;
	size_t filter_len, i;

	/* Clear matched array */
	memset(matched, 0, NAME_MAX);

	filter_len = strlen(filter);
	if (!filter_len)
		return;

	/* Find the substring */
	pos = fnstrstr(fname, filter);
	if (pos) {
		/* Convert string to wide characters to track positions */
		wchar_t fname_wcs[NAME_MAX];
		size_t fname_wcs_len = mbstowcs(fname_wcs, fname, NAME_MAX - 1);
		if (fname_wcs_len == (size_t)-1)
			return;

		/* Find position in wide character string */
		size_t matched_pos = 0;
		const char *name_ptr = fname;
		while (name_ptr < pos && matched_pos < fname_wcs_len) {
			int mb_len = mblen(name_ptr, MB_LEN_MAX);
			if (mb_len <= 0)
				break;
			name_ptr += mb_len;
			++matched_pos;
		}

		/* Mark matched positions */
		wchar_t filter_wcs[NAME_MAX];
		size_t filter_wcs_len = mbstowcs(filter_wcs, filter, NAME_MAX - 1);
		if (filter_wcs_len == (size_t)-1)
			return;

		for (i = 0; i < filter_wcs_len && matched_pos + i < NAME_MAX; ++i)
			matched[matched_pos + i] = 1;
	}
}
#endif

static int visible_fuzzy(const fltrexp_t *fltrexp, const char *fname)
{
	return fuzzy_match(fltrexp->str, fname);
}

static int (*filterfn)(const fltrexp_t *fltr, const char *fname) = &visible_str;
static int (*entrycmpfn)(const void *va, const void *vb);
static const char *fuzzy_sort_fltr;

static int fuzzy_match_score(const char *filter, const char *fname)
{
	wchar_t filter_wcs[NAME_MAX], fname_wcs[NAME_MAX];
	size_t match_pos[NAME_MAX] = {0};
	size_t filter_len, fname_len, f_idx, n_idx;
	int r = wcs_prep_filter(filter, fname, filter_wcs, fname_wcs, &filter_len, &fname_len);

	if (r != WCS_OK)
		return r == WCS_FILTER_EMPTY ? 0 : INT_MAX;

	f_idx = 0;
	n_idx = 0;

	while (f_idx < filter_len && n_idx < fname_len) {
		if (normalize_char(filter_wcs[f_idx]) == normalize_char(fname_wcs[n_idx])) {
			match_pos[f_idx] = n_idx;
			++f_idx;
		}
		++n_idx;
	}

	if (f_idx != filter_len)
		return INT_MAX;

	{
		/* f_idx == filter_len guarantees match_pos[0..filter_len - 1] were all set above */
		size_t first = match_pos[0], endpos = match_pos[filter_len - 1], span = (endpos - first) + 1;
		size_t gaps = span - filter_len, consec = 0, word_starts = 0;

		for (size_t i = 0; i < filter_len; ++i) {
			if (i > 0 && match_pos[i] == match_pos[i - 1] + 1)
				++consec;

			if (match_pos[i] == 0 || normalize_char(fname_wcs[match_pos[i] - 1]) == L' ')
				++word_starts;
		}

		return (int)((gaps * 1000) + (first * 100) + ((span - consec) * 10) - (word_starts * 5));
	}
}

static int fuzzyentrycmp(const void *va, const void *vb)
{
	const struct entry *pa = (const struct entry *)va;
	const struct entry *pb = (const struct entry *)vb;
	int sa, sb;

	if (IS_DIR_OR_DIRLNK(pb) != IS_DIR_OR_DIRLNK(pa))
		return IS_DIR_OR_DIRLNK(pb) ? 1 : -1;

	sa = fuzzy_match_score(fuzzy_sort_fltr, pa->name);
	sb = fuzzy_match_score(fuzzy_sort_fltr, pb->name);

	if (sa != sb)
		return cfg.reverse ? (sa < sb ? 1 : -1) : (sa < sb ? -1 : 1);

	return cfg.reverse ? -namecmpfn(pa->name, pb->name) : namecmpfn(pa->name, pb->name);
}

static void clearfilter(void)
{
	char * const fltr = g_ctx[cfg.curctx].c_fltr;

	if (fltr[1]) {
		fltr[REGEX_MAX - 1] = fltr[1];
		fltr[1] = '\0';
	}
}

/* Switch to filter-wait mode and clear the active filter, if any */
static void resetfilter(int *presel)
{
	if (cfg.filtermode) {
		*presel = FILTER;
		clearfilter();
	}
}

/* Directories go first, except in time order */
static int dirfirstcmp(const struct entry *pa, const struct entry *pb)
{
	return cfg.timeorder ? 0 : IS_DIR_OR_DIRLNK(pb) - IS_DIR_OR_DIRLNK(pa);
}

static int entrycmp(const void *va, const void *vb)
{
	const struct entry *pa = (pEntry)va;
	const struct entry *pb = (pEntry)vb;

	int dirs = dirfirstcmp(pa, pb);

	if (dirs)
		return dirs;

	/* Sort based on specified order */
	if (cfg.timeorder) {
		if (pb->sec > pa->sec)
			return 1;
		if (pb->sec < pa->sec)
			return -1;
		/* If sec matches, comare nsec */
		if (pb->nsec > pa->nsec)
			return 1;
		if (pb->nsec < pa->nsec)
			return -1;
	} else if (cfg.sizeorder) {
		if (pb->size > pa->size)
			return 1;
		if (pb->size < pa->size)
			return -1;
	} else if (cfg.blkorder) {
		if (pb->blocks > pa->blocks)
			return 1;
		if (pb->blocks < pa->blocks)
			return -1;
	} else if (cfg.extnorder && !IS_DIR_OR_DIRLNK(pb)) {
		char *extna = xextension(pa->name, pa->nlen - 1);
		char *extnb = xextension(pb->name, pb->nlen - 1);

		if (extna || extnb) {
			if (!extna)
				return -1;

			if (!extnb)
				return 1;

			int ret = strcasecmp(extna, extnb);

			if (ret)
				return ret;
		}
	}

	return namecmpfn(pa->name, pb->name);
}

static int reventrycmp(const void *va, const void *vb)
{
	int dirs = dirfirstcmp((pEntry)va, (pEntry)vb);

	return dirs ? dirs : -entrycmp(va, vb);
}

static int (*entrycmpfn)(const void *va, const void *vb) = &entrycmp;

/* In case of an error, resets *wch to Esc */
static int handle_alt_key(wint_t *wch)
{
	timeout(0);

	int r = get_wch(wch);

	if (r == ERR)
		*wch = ESC;
	cleartimeout();

	return r;
}

static inline int handle_event(void)
{
	if (nselected && isselfileempty())
		clearselection();
	return CONTROL('L');
}

/*
 * Returns SEL_* if key is bound and 0 otherwise.
 * Also modifies the run and env pointers (used on SEL_{RUN,RUNARG}).
 * The next keyboard input can be simulated by presel.
 */
static bool noticeredraw; /* The pending message belongs to a display toggle (. I M) */
static bool noticelong; /* Keep the pending message up for 2s (. i I) */

static void term_write_len(const char *buf, size_t len)
{
	/* The picker draws on stderr */
	int fd = g_state.picker ? STDERR_FILENO : STDOUT_FILENO;

	while (len) {
		ssize_t n = write(fd, buf, len);

		if (n > 0) {
			buf += n;
			len -= n;
		} else if (!n || errno != EINTR)
			return;
	}
}

static void term_write(const char *mode)
{
	term_write_len(mode, xstrlen(mode));
}

/* A reload would drop the totals D calculated */
static bool has_dusz(void)
{
	for (int r = 0; r < ndents; ++r)
		if (pdents[r].dusz)
			return TRUE;

	return FALSE;
}

static int nextsel(int presel)
{
	static bool focuslost;
	wint_t c = presel;
	bool redrawonly = noticeredraw;
	bool longwait = noticelong;

	noticeredraw = noticelong = FALSE;
	int i = 0;
	bool escaped = FALSE;

	if (c == 0 || c == MSGWAIT) {
try_quit:
		if (longwait)
			timeout(2000);
		img_draw();
		term_write(FOCUS_REPORT_ON);
		i = get_wch(&c);
		term_write(FOCUS_REPORT_OFF);
		if (longwait) {
			longwait = FALSE;
			settimeout();
		}
		//DPRINTF_D(c);
		//DPRINTF_S(keyname(c));

#ifdef KEY_RESIZE
		if (c == KEY_RESIZE)
			handle_key_resize();
#endif

		/* Handle Alt+key */
		if (c == ESC) {
			timeout(0);
			i = get_wch(&c);
			if (i != ERR) {
				if (c == ESC)
					c = 'q'; /* Quit context */
				else {
					unget_wch(c);
					c = ';';
				}
				settimeout();
			} else if (escaped) {
				settimeout();
				c = CONTROL('Q');
			} else {
#ifndef NOFIFO
				if (!g_state.fifomode)
					notify_fifo(TRUE); /* Send hovered path to NNN_FIFO */
#endif
				escaped = TRUE;
				settimeout();
				goto try_quit;
			}
		}

		if (i == ERR && presel == MSGWAIT)
			c = redrawonly ? MSGDONE : ((cfg.filtermode || filterset()) ? FILTER : CONTROL('L'));
		else if (c == FILTER || c == CONTROL('L'))
			/* Clear previous filter when manually starting */
			clearfilter();

		/*
		 * Back from another pane or app, where files or git state may have changed: reload.
		 * Only after a loss, as some terminals report focus as soon as it is asked for.
		 */
		if (i == KEY_CODE_YES && c == KEY_FOCUS_LOST)
			focuslost = TRUE;
		else if (i == KEY_CODE_YES && c == KEY_FOCUS_GAINED && focuslost) {
			focuslost = FALSE;
			if (!cfg.blkorder && !filterset() && !has_dusz())
				c = handle_event();
		}
	}

	if (i == ERR) {
		++idle;

		/*
		 * Do not check for directory changes in du mode.
		 * A redraw forces du calculation.
		 * Check for changes every odd second.
		 */
#ifdef LINUX_INOTIFY
		if (!cfg.blkorder && inotify_wd >= 0 && (idle & 1)) {
			struct inotify_event *event;
			char inotify_buf[EVENT_BUF_LEN] = {0};

			i = read(inotify_fd, inotify_buf, EVENT_BUF_LEN);
			if (i > 0) {
				for (char *ptr = inotify_buf;
				     ptr + ((struct inotify_event *)ptr)->len < inotify_buf + i;
				     ptr += sizeof(struct inotify_event) + event->len) {
					event = (struct inotify_event *)ptr;
					DPRINTF_D(event->wd);
					DPRINTF_D(event->mask);
					if (!event->wd)
						break;

					if (event->mask & INOTIFY_MASK) {
						c = handle_event();
						break;
					}
				}
				DPRINTF_S("inotify read done");
			}
		}
#elif defined(BSD_KQUEUE)
		if (!cfg.blkorder && event_fd >= 0 && (idle & 1)) {
			struct kevent event_data[NUM_EVENT_SLOTS] = {0};

			if (kevent(kq, events_to_monitor, NUM_EVENT_SLOTS,
				   event_data, NUM_EVENT_FDS, &gtimeout) > 0)
				c = handle_event();
		}
#elif defined(HAIKU_NM)
		if (!cfg.blkorder && haiku_nm_active && (idle & 1) && haiku_is_update_needed(haiku_hnd))
			c = handle_event();
#endif
	} else
		idle = 0;

	for (i = 0; i < (int)ELEMENTS(bindings); ++i)
		if (c == bindings[i].sym)
			return bindings[i].act;

	return 0;
}

static int getorderstr(char *sort)
{
	int i = 0;

	if (cfg.showhidden)
		sort[i++] = 'H';

	if (cfg.timeorder)
		sort[i++] = "ACMD"[cfg.timetype];
	else if (cfg.sizeorder)
		sort[i++] = 'S';
	else if (cfg.extnorder)
		sort[i++] = 'E';

	if (entrycmpfn == &reventrycmp)
		sort[i++] = 'R';

	if (namecmpfn == &xstrverscasecmp)
		sort[i++] = 'V';

	if (i)
		sort[i] = ' ';

	return i;
}

static void showfilterinfo(void)
{
	int i = 0;
	char info[REGEX_MAX] = "\0\0\0\0\0";

	/* With pills the mode and case are in the prompt (printfilterline) and the sort flags in the status bar */
	if (pills_on() && !(cfg.fileinfo && ndents))
		return;

	i = getorderstr(info);

	if (cfg.fileinfo && ndents && get_output("file", "-b", pdents[cur].name, -1, FALSE))
		mvaddstr(xlines - 2, 2, g_buf);
	else {
		const char *mode = cfg.regex ? "reg" : (cfg.fuzzy ? "fzy" : "str");
		const char *icase = (fnstrstr == &strcasestr) ? "ic" : "noic";

		snprintf(info + i, REGEX_MAX - i - 1, "  %s [/], %s [:]", mode, icase);
	}

	mvaddstr(xlines - 2, xcols - xstrlen(info), info);
}

/*
 * Filter prompt line. With pills the mode and its keys are the leading pill: "str /:" ignores case,
 * "STR /:" is case sensitive; the typed text follows.
 */
static void printfilterline(const char *ln)
{
	if (!pills_on()) {
		printmsg_nc(ln);
		return;
	}

	const char *mode = cfg.regex ? "reg" : (cfg.fuzzy ? "fzy" : "str");
	bool sens = (fnstrstr != &strcasestr);

	/* Orange like the other prompts */
	int pair = msgcolor ? C_MSG : 0;

	tolastln();
	pill_open_pair(pair);
	for (; *mode; ++mode)
		addch(sens ? toupper((uchar_t)*mode) : *mode);
	addstr(" [/][:]");
	pill_close_pair(pair);
	attron_curctx(); /* The typed filter stays in the context color */
	addstr(ln + 1);
	clrtoeol();
}

static void showfilter(char *str)
{
	attron_curctx();
	showfilterinfo();
	printfilterline(str);
	attroff_curctx();
}

static inline void swap_ent(int id1, int id2)
{
	struct entry _dent, *pdent1 = &pdents[id1], *pdent2 =  &pdents[id2];

	*(&_dent) = *pdent1;
	*pdent1 = *pdent2;
	*pdent2 = *(&_dent);
}

#ifdef PCRE2
static int fill(const char *fltr, pcre2_code *pcre2x)
#else
static int fill(const char *fltr, regex_t *re)
#endif
{
#ifdef PCRE2
	fltrexp_t fltrexp = { .pcre2x = pcre2x, .str = fltr };
#else
	fltrexp_t fltrexp = { .regex = re, .str = fltr };
#endif

	int count = 0;

	while (count < ndents) {
		if (filterfn(&fltrexp, pdents[count].name) == 0) {
			if (count != --ndents)
				swap_ent(count, ndents);
		} else
			++count;
	}

	return ndents;
}

static int matches(const char *fltr)
{
	fitcount = -1;

#ifdef PCRE2
	pcre2_code *pcre2x = NULL;

	/* Search filter */
	if (cfg.regex && setfilter(&pcre2x, fltr))
		return -1;

	ndents = fill(fltr, pcre2x);

	if (cfg.regex)
		pcre2_code_free(pcre2x);
#else
	regex_t re;

	/* Search filter */
	if (cfg.regex && setfilter(&re, fltr))
		return -1;

	ndents = fill(fltr, &re);

	if (cfg.regex)
		regfree(&re);
#endif

	if (cfg.fuzzy && fltr[0]) {
		fuzzy_sort_fltr = fltr;
		ENTSORT(pdents, ndents, fuzzyentrycmp);
		fuzzy_sort_fltr = NULL;
	} else
		ENTSORT(pdents, ndents, entrycmpfn);

	return ndents;
}

/*
 * Return the position of the matching entry or 0 otherwise
 * Note there's no NULL check for fname
 */
static int dentfind(const char *fname, int n)
{
	for (int i = 0; i < n; ++i)
		if (xstrcmp(fname, pdents[i].name) == 0)
			return i;

	return 0;
}

static int findtotal; /* All entries, set while ^K from the filter prompt runs */

static int filterentries(char *path, char *lastname)
{
	alignas(max_align_t) wchar_t wln[REGEX_MAX];
	char *ln = g_ctx[cfg.curctx].c_fltr;
	wint_t ch[1];
	int r, total = ndents, len;
	char *pln = g_ctx[cfg.curctx].c_fltr + 1;

	DPRINTF_S(__func__);

	if (findtotal) /* Back from ^K, the list is still filtered */
		total = ndents = findtotal;

	if (ndents && (ln[0] == FILTER || ln[0] == RFILTER) && *pln) {
		if (matches(pln) != -1) {
			move_cursor(dentfind(lastname, ndents), 0);
			redraw(path);
		}

		if (!cfg.filtermode && !findtotal) {
			statusbar(path);
			return 0;
		}

		len = mbstowcs(wln, ln, REGEX_MAX);
	} else {
		ln[0] = wln[0] = cfg.regex ? RFILTER : FILTER;
		ln[1] = wln[1] = '\0';
		len = 1;
	}

	cleartimeout();
	curs_set(TRUE);
#ifdef NOBRAILLE
	leaveok(stdscr, FALSE);
#endif
	showfilter(ln);

	while ((img_draw(), r = get_wch(ch)) != ERR) {
		//DPRINTF_D(*ch);
		//DPRINTF_S(keyname(*ch));

		switch (*ch) {
#ifdef KEY_RESIZE
		case 0: // fallthrough
		case KEY_RESIZE:
			clearoldprompt();
			redraw(path);
			showfilter(ln);
			continue;
#endif
		case KEY_DC: // fallthrough
		case KEY_BACKSPACE: // fallthrough
		case '\b': // fallthrough
		case DEL: /* handle DEL */
			if (len != 1) {
				wln[--len] = '\0';
				wcstombs(ln, wln, REGEX_MAX);
				ndents = total;
			} else {
				*ch = FILTER;
				goto end;
			}
			// fallthrough
		case CONTROL('L'):
			if (*ch == CONTROL('L')) {
				if (wln[1]) {
					ln[REGEX_MAX - 1] = ln[1];
					ln[1] = wln[1] = '\0';
					len = 1;
					ndents = total;
				} else if (ln[REGEX_MAX - 1]) { /* Show the previous filter */
					ln[1] = ln[REGEX_MAX - 1];
					ln[REGEX_MAX - 1] = '\0';
					len = mbstowcs(wln, ln, REGEX_MAX);
				} else
					goto end;
			}

			/* Go to the top, we don't know if the hovered file will match the filter */
			cur = 0;

			if (matches(pln) != -1)
				redraw(path);

			showfilter(ln);
			continue;
#ifndef NOMOUSE
		case KEY_MOUSE:
		{
			MEVENT event = {0};
			getmouse(&event);
			if (event.bstate == 0)
				continue;
			ungetmouse(&event);
			goto end;
		}
#endif
		case ESC:
			if (handle_alt_key(ch) != ERR) {
				if (*ch == ESC) /* Handle Alt+Esc */
					*ch = 'q'; /* Quit context */
				else {
					unget_wch(*ch);
					*ch = ';'; /* Run plugin */
				}
			}
			goto end;
		}

		if (r != OK) /* Handle Fn keys in main loop */
			break;

		/* Handle all control chars in main loop */
		if (*ch < ASCII_MAX && keyname(*ch)[0] == '^' && *ch != '^')
			goto end;

		if (len == 1) {
			if (*ch == '?') /* Help and config key, '?' is an invalid regex */
				goto end;

			if (cfg.filtermode) {
				switch (*ch) {
				case '\'': // fallthrough /* Go to first non-dir file */
				case '+': // fallthrough /* Toggle file selection */
				case ',': // fallthrough /* Mark CWD */
				case '-': // fallthrough /* Visit last visited dir */
				case '.': // fallthrough /* Show hidden files */
				case ':': // fallthrough /* Go to a typed path */
				case ';': // fallthrough /* Run plugin key */
				case '=': // fallthrough /* Launch app */
				case '>': // fallthrough /* Export file list */
				case '@': // fallthrough /* Visit start dir */
				case ']': // fallthorugh /* Prompt key */
				case '`': // fallthrough /* Visit / */
				case '~': /* Go HOME */
					goto end;
				}
			}

			/* Toggle case-sensitivity */
			if (*ch == CASE) {
				fnstrstr = (fnstrstr == &strcasestr) ? &strstr : &strcasestr;
#ifdef PCRE2
				pcre2flags ^= PCRE2_CASELESS;
#else
				regflags ^= REG_ICASE;
#endif
				showfilter(ln);
				continue;
			}

			/* Toggle string/fuzzy/regex filter */
			if (*ch == FILTER) {
				if (cfg.regex) {
					/* regex -> string */
					ln[0] = FILTER;
					cfg.regex = 0;
					filterfn = &visible_str;
				} else if (!cfg.fuzzy) {
					/* string -> fuzzy */
					ln[0] = FILTER;
					cfg.fuzzy = 1;
					filterfn = &visible_fuzzy;
				} else {
					/* fuzzy -> regex */
					ln[0] = RFILTER;
					cfg.regex = 1;
					cfg.fuzzy = 0;
					filterfn = &visible_re;
				}
				wln[0] = (uchar_t)ln[0];
				showfilter(ln);
				continue;
			}

			/* Reset cur in case it's a repeat search */
			cur = 0;
		} else if (len == REGEX_MAX - 1)
			continue;

		if (*ch != FILTER) {
			wln[len] = (wchar_t)*ch;
			wln[++len] = '\0';
			wcstombs(ln, wln, REGEX_MAX);
		}

		/* Forward-filtering optimization:
		 * - new matches can only be a subset of current matches.
		 */
		/* ndents = total; */
		r = matches(pln);
		if (r <= 0) {
			if (r == 0)
				unget_wch(KEY_BACKSPACE);
			attron_curctx();
			printfilterline(ln);
			attroff_curctx();
			continue;
		}

		if (cfg.autoenter) {
			/* If the only match is a dir, cd into it */
			if ((ndents == 1) && (pdents[0].flags & DIR_OR_DIRLNK) && xdiraccess(pdents[0].name)) {
				*ch = KEY_ENTER;
				cur = 0;
				goto end;
			} else if ((*ch == FILTER) && *pln) {
				/* If an exactly matching dir is present and filter key pressed, cd into it */
				r = dentfind(pln, ndents);
				if (((r > 0) || (xstrcmp(pln, pdents[r].name) == 0))
						&& (pdents[r].flags & DIR_OR_DIRLNK)
						&& xdiraccess(pdents[r].name)) {
					*ch = KEY_ENTER;
					cur = r;
					goto end;
				}
			}
		}

		/*
		 * redraw() should be above the auto-enter optimization, for
		 * the case where there's an issue with dir auto-enter, say,
		 * due to a permission problem. The transition is _jumpy_ in
		 * case of such an error. However, we optimize for successful
		 * cases where the dir has permissions. This skips a redraw().
		 */
		redraw(path);
		showfilter(ln);
	}
end:
	/* Clear the info line after the down arrow */
	move(xlines - 2, 2);
	clrtoeol();

	/* Save last working filter in-filter */
	if (ln[1])
		ln[REGEX_MAX - 1] = ln[1];

	/* Save current */
	copycurname(lastname);

	curs_set(FALSE);
#ifdef NOBRAILLE
	leaveok(stdscr, TRUE);
#endif
	settimeout();
	findtotal = (*ch == CONTROL('K')) ? total : 0;

	/* Return keys for navigation etc. */
	return *ch;
}

/* Next older (up) or newer command that starts with prefix and differs from line, NULL if none */
static char *getcmdfromhist(bool up, const char *prefix, const char *line)
{
	if (lastcmdpos == INVALID_POS) /* No entry in history */
		return NULL;

	size_t len = xstrlen(prefix);
	int pos = (selcmdpos == INVALID_POS) ? lastcmdpos + 1 : selcmdpos;

	while (up ? (--pos >= 0) : (++pos <= lastcmdpos))
		if (!strncmp(cmd_hist[pos], prefix, len) && strcmp(cmd_hist[pos], line) != 0) {
			selcmdpos = pos;
			return cmd_hist[pos];
		}

	return NULL;
}

/* Makes cmd the latest entry; an earlier copy of it is dropped, else the oldest if full */
static void addcmdtohist(const char *cmd)
{
	char *entry = NULL;
	int pos, count = (lastcmdpos == INVALID_POS) ? 0 : lastcmdpos + 1;

	for (pos = count - 1; pos >= 0; --pos)
		if (!strcmp(cmd_hist[pos], cmd)) {
			entry = cmd_hist[pos];
			break;
		}

	if (!entry) {
		entry = xstrdup(cmd);
		if (!entry)
			return;

		if (count == MAX_HISTORY) {
			free(cmd_hist[0]);
			pos = 0;
		} else
			pos = count++;
	}

	for (; pos < count - 1; ++pos)
		cmd_hist[pos] = cmd_hist[pos + 1];
	cmd_hist[count - 1] = entry;
	lastcmdpos = count - 1;
}

/* Adds the recent single-line commands of the zsh history, once, if the shell is zsh */
static void read_zsh_history(void)
{
	static bool done;
	const char *name = strrchr(shell, '/');
	const char *file = getenv("HISTFILE");
	char path[PATH_MAX];
	char *line = NULL;
	size_t size = 0;
	ssize_t len;
	bool skip = FALSE;

	if (done || strcmp(name ? name + 1 : shell, "zsh") != 0)
		return;
	done = TRUE;

	if (!file || !*file) {
		mkpath(home, ".zsh_history", path);
		file = path;
	}

	FILE *f = fopen(file, "r");

	if (!f)
		return;

	/* Start near the end and drop the line that the seek landed in */
	if (!fseek(f, -HIST_TAIL, SEEK_END))
		skip = TRUE;

	while ((len = getline(&line, &size, f)) > 0) {
		if (line[len - 1] == '\n')
			line[--len] = '\0';

		/* A trailing backslash continues the command on the next line */
		bool more = len && line[len - 1] == '\\';

		if (skip || more) {
			skip = more;
			continue;
		}

		/* zsh stores some bytes as 0x83 followed by the byte XOR 32 */
		char *dst = line;

		for (const char *src = line; *src; ++src)
			*dst++ = ((uchar_t)*src == 0x83 && src[1]) ? (*++src ^ 32) : *src;
		*dst = '\0';

		/* Extended format is ": <time>:<duration>;<command>" */
		char *cmd = line;

		if (cmd[0] == ':' && cmd[1] == ' ') {
			char *semi = strchr(cmd, ';');

			if (semi)
				cmd = semi + 1;
		}

		if (*cmd && xstrlen(cmd) < READLINE_MAX)
			addcmdtohist(cmd);
	}

	free(line);
	fclose(f);
}

#ifdef NORL
static void xread_history(const char *histpath)
{
	int linesread = 0;
	size_t len = 0;
	ssize_t read;
	char *line = NULL;
	FILE *fptr = fopen(histpath, "r");

	/* We want to open for reading, ignore errors */
	if (fptr) {
		while ((linesread++ < MAX_HISTORY) && ((read = getline(&line, &len, fptr)) != -1))
		{
			if (line[read - 1] == NEWLINE_CHAR)
				line[read - 1] = '\0';
			addcmdtohist(line);
		}

		free(line);
	}
}

/* Populates the history file from the command history */
static void xwrite_history(const char *histpath)
{
	if (lastcmdpos == INVALID_POS)
		return;

	FILE *fptr = fopen(histpath, "w");

	if (fptr)
		for (uchar_t pos = 0; pos <= lastcmdpos; ++pos)
			fprintf(fptr, "%s\n", cmd_hist[pos]);
	else
		xerror();
}
#endif

/* Last C / ^B result: newline separated names or paths, pasted with ^Y in prompts */
static char *yankbuf;
static uint_t nyank;

/* Pipe text to the system clipboard; failure is ignored (the yank buffer still works) */
static void clipwrite(const char *text, size_t len)
{
#ifdef __APPLE__
	FILE *fp = popen("pbcopy", "w");
#else
	FILE *fp = popen("wl-copy 2>/dev/null || xclip -selection clipboard 2>/dev/null"
			 " || xsel -ib 2>/dev/null", "w");
#endif
	if (!fp)
		return;

	fwrite(text, 1, len, fp);
	pclose(fp);
}

/* Copy names (or full paths) of the selection, else of the hovered entry; returns the count */
static uint_t yankentries(const char *dir, bool fullpath)
{
	size_t cap = 0, len = 0;
	uint_t count = 0;
	char *out = NULL, *p;
	const char *ent;

	if (nselected) {
		cap = selbufpos + 1;
	} else if (ndents) {
		cap = strlen(dir) + NAME_MAX + 3;
	} else
		return 0;

	out = xrealloc(NULL, cap);
	if (!out)
		errexit();

	for (p = nselected ? pselbuf : NULL; ; ) {
		size_t elen;

		if (nselected) {
			if (p >= pselbuf + selbufpos)
				break;
			ent = p;
			p += strlen(p) + 1;
			if (!fullpath)
				ent = xbasename((char *)ent);
		} else {
			if (count)
				break;
			if (fullpath) {
				mkpath(dir, pdents[cur].name, g_buf);
				ent = g_buf;
			} else
				ent = pdents[cur].name;
		}

		elen = strlen(ent);
		if (len + elen + 2 > cap) {
			cap = len + elen + 2;
			out = xrealloc(out, cap);
			if (!out)
				errexit();
		}

		memcpy(out + len, ent, elen);
		len += elen;
		out[len++] = '\n';
		++count;
	}

	out[len] = '\0';
	free(yankbuf);
	yankbuf = out;
	nyank = count;
	clipwrite(out, len - 1); /* No trailing newline */
	return count;
}

/* Show a prompt with input string and return the changes */
static char *xreadline(const char *prefill, const char *prompt)
{
	size_t len, pos, lpos;
	int x, r;
	const int WCHAR_T_WIDTH = sizeof(wchar_t);
	wint_t ch[1];
	wchar_t * const buf = malloc(sizeof(wchar_t) * (READLINE_MAX + 1)); // 1 element extra for handling full-width characters
	int tab_cycle = -1;   /* index into pdents for Tab cycling, -1 = inactive */
	size_t tab_basepos = 0; /* position in buf before Tab insertion */
	size_t hist_prelen = (size_t)-1; /* length of the history search prefix, -1 = inactive */

	if (!buf)
		errexit();

	cleartimeout();
	printmsg(prompt);

	if (prefill) {
		DPRINTF_S(prefill);
		len = pos = mbstowcs(buf, prefill, READLINE_MAX);
	} else
		len = (size_t)-1;

	if (len == (size_t)-1) {
		buf[0] = '\0';
		len = pos = 0;
	}

	x = getcurx(stdscr);
	curs_set(TRUE);
#ifdef NOBRAILLE
	leaveok(stdscr, FALSE);
#endif

	while (1) {
		buf[len] = ' ';
		buf[len + 1] = ' '; // Handle full-width characters

		move(xlines - 1, x);
		clrtoeol();
		attron_curctx();
		if (pos > (size_t)(xcols - x)) {
			mvaddnwstr(xlines - 1, x, buf + (pos - (xcols - x) + 1), xcols - x + 1);
			move(xlines - 1, xcols - 1);
		} else {
			mvaddnwstr(xlines - 1, x, buf, len + 2);
			move(xlines - 1, x + wcswidth(buf, pos));
		}
		attroff_curctx();

		r = get_wch(ch);
		if (r == ERR)
			continue;

		if (!(r == OK && *ch == '\t'))
			tab_cycle = -1;
		if (!(r == KEY_CODE_YES && (*ch == KEY_UP || *ch == KEY_DOWN)))
			hist_prelen = (size_t)-1;

		if (r == OK) {
			switch (*ch) {
			case KEY_ENTER: // fallthrough
			case '\n': // fallthrough
			case '\r':
				goto END;
			case CONTROL('D'):
				if (pos < len)
					++pos;
				else if (!(pos || len)) { /* Exit on ^D at empty prompt */
					len = 0;
					goto END;
				} else
					continue;
				// fallthrough
			case DEL: // fallthrough
			case '\b': /* rhel25 sends '\b' for backspace */
				if (pos > 0) {
					memmove(buf + pos - 1, buf + pos,
						(len - pos) * WCHAR_T_WIDTH);
					--len, --pos;
				}
				continue;
			case '\t':
				if (ndents) {
					int idx;

					if (tab_cycle < 0) {
						/* First Tab: start cycling from cur */
						tab_basepos = pos;
						/* Only allow appending at end */
						if (len != pos)
							continue;
						idx = cur;
					} else {
						/* Subsequent Tab: remove previous insertion, advance */
						len = pos = tab_basepos;
						idx = (tab_cycle + 1) % ndents;
					}

					char *escptr = g_buf;
					size_t esclen = CMD_LEN_MAX;
					ssize_t elen = shell_escape(&escptr, &esclen, pdents[idx].name);

					if (elen > 0 && (tab_basepos < (READLINE_MAX - (size_t)elen))) {
						buf[tab_basepos] = '\0';
						lpos = mbstowcs(NULL, g_buf, 0);
						pos = tab_basepos + mbstowcs(buf + tab_basepos, g_buf, lpos + 1);
						len = pos;
						tab_cycle = idx;
					}
				}
				continue;
			case CONTROL('G'): // fallthrough
			case CONTROL('Y'): /* Paste the first yanked name/path */
				if (yankbuf && *yankbuf) {
					char *nl = strchr(yankbuf, '\n');
					size_t ylen = nl ? (size_t)(nl - yankbuf) : strlen(yankbuf);
					wchar_t *ybuf = malloc(sizeof(wchar_t) * (ylen + 1));
					size_t wlen = (size_t)-1;

					if (ybuf) {
						char *ytmp = xstrdup(yankbuf);

						if (ytmp) {
							ytmp[ylen] = '\0';
							wlen = mbstowcs(ybuf, ytmp, ylen + 1);
							free(ytmp);
						}

						if (wlen != (size_t)-1 && wlen + len < READLINE_MAX - 1) {
							memmove(buf + pos + wlen, buf + pos,
								(len - pos) * WCHAR_T_WIDTH);
							memcpy(buf + pos, ybuf, wlen * WCHAR_T_WIDTH);
							len += wlen, pos += wlen;
						}
						free(ybuf);
					}
				}
				continue;
			case CONTROL('F'):
				if (pos < len)
					++pos;
				continue;
			case CONTROL('B'):
				if (pos > 0)
					--pos;
				continue;
			case CONTROL('W'):
				printmsg(prompt);
				lpos = pos;
				while (pos > 0 && ISSPACE(buf[pos-1]))
					--pos;
				while (pos > 0 && !ISSPACE(buf[pos-1]))
					--pos;
				memmove(buf + pos, buf + lpos, (len - lpos) * WCHAR_T_WIDTH);
				len -= lpos - pos;
				continue;
			case CONTROL('K'):
				printmsg(prompt);
				len = pos;
				continue;
			case CONTROL('L'):
				printmsg(prompt);
				len = pos = 0;
				continue;
			case CONTROL('A'):
				pos = 0;
				continue;
			case CONTROL('E'):
				pos = len;
				continue;
			case CONTROL('U'):
				printmsg(prompt);
				memmove(buf, buf + pos, (len - pos) * WCHAR_T_WIDTH);
				len -= pos;
				pos = 0;
				continue;
			case ESC: /* Exit prompt on Esc, but just filter out Alt+key */
				if (handle_alt_key(ch) != ERR) {
					switch (*ch) {
					case 'd':
						printmsg(prompt);
						lpos = pos;
						while (pos < len && !iswalnum(buf[pos + 1]))
							++pos;
						while (pos < len && iswalnum(buf[++pos]));
						memmove(buf + lpos, buf + pos, (len - pos) * WCHAR_T_WIDTH);
						len -= pos - lpos;
						pos = lpos;
						continue;
					case KEY_BACKSPACE:
						printmsg(prompt);
						lpos = pos;
						while (pos > 0 && !iswalnum(buf[pos - 1]))
							--pos;
						while (pos > 0 && iswalnum(buf[pos - 1]))
							--pos;
						memmove(buf + pos, buf + lpos, (len - lpos) * WCHAR_T_WIDTH);
						len -= lpos - pos;
						continue;
					case 'f':
						while (pos < len && !iswalnum(buf[pos + 1]))
							++pos;
						while (pos < len && iswalnum(buf[++pos]));
						continue;
					case 'b':
						while (pos > 0 && !iswalnum(buf[pos - 1]))
							--pos;
						while (pos > 0 && iswalnum(buf[pos - 1]))
							--pos;
						continue;
					}
					continue;
				}

				len = 0;
				goto END;
			}

			/* Filter out all other control chars */
			if (*ch < ASCII_MAX && keyname(*ch)[0] == '^')
				continue;

			if (pos < READLINE_MAX - 1) {
				memmove(buf + pos + 1, buf + pos,
					(len - pos) * WCHAR_T_WIDTH);
				buf[pos] = *ch;
				++len, ++pos;
				continue;
			}
		} else {
			switch (*ch) {
#ifdef KEY_RESIZE
			case KEY_RESIZE:
				clearoldprompt();
				xlines = LINES;
				printmsg(prompt);
				break;
#endif
			case KEY_LEFT:
				if (pos > 0)
					--pos;
				break;
			case KEY_RIGHT:
				if (pos < len)
					++pos;
				break;
			case KEY_BACKSPACE:
				if (pos > 0) {
					memmove(buf + pos - 1, buf + pos,
						(len - pos) * WCHAR_T_WIDTH);
					--len, --pos;
				}
				break;
			case KEY_DC:
				if (pos < len) {
					memmove(buf + pos, buf + pos + 1,
						(len - pos - 1) * WCHAR_T_WIDTH);
					--len;
				}
				break;
			case KEY_END:
				pos = len;
				break;
			case KEY_HOME:
				pos = 0;
				break;
			case KEY_UP: // fallthrough
			case KEY_DOWN:
			{
				if (!prompt || (prompt != shprompt))
					break;

				/* As zsh history-beginning-search: match what is left of the cursor */
				if (hist_prelen == (size_t)-1)
					hist_prelen = pos;

				char prefix[CMD_LEN_MAX], line[CMD_LEN_MAX];
				wchar_t saved = buf[hist_prelen];

				buf[len] = '\0';
				if (wcstombs(line, buf, CMD_LEN_MAX - 1) == (size_t)-1)
					break;
				line[CMD_LEN_MAX - 1] = '\0';
				buf[hist_prelen] = '\0';
				size_t n = wcstombs(prefix, buf, CMD_LEN_MAX - 1);

				buf[hist_prelen] = saved;
				if (n == (size_t)-1)
					break;
				prefix[CMD_LEN_MAX - 1] = '\0';

				char *cmd = getcmdfromhist(*ch == KEY_UP, prefix, line);

				if (!cmd) {
					if (*ch == KEY_UP)
						break;
					/* Down past the latest match restores what was typed */
					selcmdpos = INVALID_POS;
					cmd = prefix;
				}

				n = mbstowcs(buf, cmd, READLINE_MAX);
				if (n == (size_t)-1)
					n = 0;
				printmsg(prompt);
				len = n;
				pos = hist_prelen ? MIN(hist_prelen, len) : len;
				break;
			}
			default:
				break;
			}
		}
	}

END:
	curs_set(FALSE);
#ifdef NOBRAILLE
	leaveok(stdscr, TRUE);
#endif
	settimeout();
	printmsg("");

	buf[len] = '\0';

	pos = wcstombs(g_buf, buf, READLINE_MAX - 1);
	if (pos >= READLINE_MAX - 1)
		g_buf[READLINE_MAX - 1] = '\0';

	free(buf);
	return g_buf;
}

#ifndef NORL
/*
 * Caller should check the value of presel to confirm if it needs to wait to show warning
 */
static char *getreadline(const char *prompt)
{
	exitcurses();

	char *input = readline(prompt);

	refresh();

	if (input && input[0]) {
		add_history(input);
		xstrsncpy(g_buf, input, CMD_LEN_MAX);
		free(input);
		return g_buf;
	}

	free(input);
	return NULL;
}
#endif

/*
 * Create symbolic/hard link(s) to file(s) in selection list
 * Returns the number of links created, -1 on error
 */
static int xlink(char *prefix, char *path, char *curfname, char *buf, int type)
{
	int count = 0, choice;
	char *psel = pselbuf, *fname;
	size_t pos = 0, len, r;
	int (*link_fn)(const char *, const char *) = NULL;
	char lnpath[PATH_MAX];

	choice = get_cur_or_sel(MSG_CUR_SEL_OPTS);
	if (!choice)
		return -1;

	if (type == 's') /* symbolic link */
		link_fn = &symlink;
	else /* hard link */
		link_fn = &link;

	if (choice == 'c' || (nselected == 1)) {
		prefix = abspath(prefix, path, lnpath); /* Generate link path */
		if (!prefix)
			return -1;

		if (choice == 'c')
			mkpath(path, curfname, buf); /* Generate target file path */

		if (!link_fn((choice == 'c') ? buf : pselbuf, lnpath)) {
			if (choice == 's')
				clearselection();
			return 1; /* One link created */
		}
		return 0;
	}

	r = xstrsncpy(buf, prefix, NAME_MAX + 1); /* Copy prefix */

	while (pos < selbufpos) {
		len = xstrlen(psel);
		fname = xbasename(psel);

		xstrsncpy(buf + r - 1, fname, NAME_MAX - r); /* Suffix target file name */
		mkpath(path, buf, lnpath); /* Generate link path */

		if (!link_fn(psel, lnpath))
			++count;

		pos += len + 1;
		psel += len + 1;
	}

	if (count == nselected) /* Clear selection if all links are generated */
		clearselection();
	return count;
}

static bool parsekvpair(kv **arr, char **envcpy, const uchar_t id, uchar_t *items)
{
	bool new = TRUE;
	const uchar_t INCR = 8;
	uint_t i = 0;
	kv *kvarr = NULL;
	char *ptr = getenv(env_cfg[id]);

	if (!ptr || !*ptr)
		return TRUE;

	*envcpy = xstrdup(ptr);
	if (!*envcpy) {
		xerror();
		return FALSE;
	}

	ptr = *envcpy;

	while (*ptr && i < 100) {
		if (new) {
			if (!(i & (INCR - 1))) {
				kvarr = xrealloc(kvarr, sizeof(kv) * (i + INCR));
				*arr = kvarr;
				if (!kvarr) {
					xerror();
					return FALSE;
				}
				memset(kvarr + i, 0, sizeof(kv) * INCR);
			}
			kvarr[i].key = (uchar_t)*ptr;
			if (*++ptr != ':' || *++ptr == '\0' || *ptr == ';')
				return FALSE;
			kvarr[i].off = ptr - *envcpy;
			++i;

			new = FALSE;
		}

		if (*ptr == ';') {
			*ptr = '\0';
			new = TRUE;
		}

		++ptr;
	}

	*items = i;
	return ((i != 0) && (i <= 100));
}

/*
 * Get the value corresponding to a key
 *
 * NULL is returned in case of no match, path resolution failure etc.
 * buf would be modified, so check return value before access
 */
static char *get_kv_val(kv *kvarr, char *buf, int key, uchar_t max, uchar_t id)
{
	char *val;

	if (!kvarr)
		return NULL;

	for (int r = 0; r < max && kvarr[r].key; ++r) {
		if (kvarr[r].key == key) {
			/* Do not allocate new memory for plugin */
			if (id == NNN_PLUG)
				return pluginstr + kvarr[r].off;

			val = bmstr + kvarr[r].off;
			bool tilde = convert_tilde(val, g_buf);
			return abspath((tilde ? g_buf : val), NULL, buf);
		}
	}

	DPRINTF_S("Invalid key");
	return NULL;
}

static int get_kv_key(kv *kvarr, char *val, uchar_t max, uchar_t id)
{
	if (!kvarr)
		return -1;

	if (id != NNN_ORDER) /* For now this function supports only order string */
		return -1;

	for (int r = 0; r < max && kvarr[r].key; ++r) {
		if (xstrcmp((orderstr + kvarr[r].off), val) == 0)
			return kvarr[r].key;
	}

	return -1;
}

static size_t get_git_statuses(const char *path)
{
#define GIT_DOTFILES "git --git-dir=\"$HOME/.dotfiles\" --work-tree=\"$HOME\""
#define GIT_STATUS_ARGS " -c core.quotePath= status -s --no-renames --ignored=matching -uall . 2>/dev/null"
	/* The shell expands "$HOME" quoted, so no path is ever spliced into the command */
	FILE *fp = popen((home && !xstrcmp(path, home))
			 ? GIT_DOTFILES GIT_STATUS_ARGS
			 : "git" GIT_STATUS_ARGS, "r");
	char status[PATH_MAX];
	size_t pathindex, i = -1;
	git_statuses.show = FALSE;

	if (!fp)
		return 0;

	while (fgets(status, PATH_MAX, fp)) {
		pathindex = (status[3] == '"') ? 4 : 3;
		if (!cfg.showhidden && !cfg.gitonly && status[pathindex] == '.')
			continue;
		status[xstrlen(status) - pathindex + 2] = '\0';
		git_statuses.statuses = xrealloc(git_statuses.statuses, sizeof(git_status_t) * (++i + 1));
		git_statuses.statuses[i].status[0] = status[0];
		git_statuses.statuses[i].status[1] = status[1];
		mkpath(path, status + pathindex, git_statuses.statuses[i].path);
	}

	pclose(fp);
	return (i + 1);
}

/* Names in the current directory that hold something `git ls-files` lists, sorted */
static char **tracked;
static size_t ntracked;

static int namecmp(const void *a, const void *b)
{
	return strcmp(*(char * const *)a, *(char * const *)b);
}

/* Top of the work tree holding the current directory; under $HOME, folders outside any belong to ~/.dotfiles */
static char *get_git_root(const char *path, char *root)
{
	FILE *fp = popen("git rev-parse --show-toplevel 2>/dev/null", "r");
	char dotfiles[PATH_MAX];
	size_t len;

	*root = '\0';
	if (fp) {
		if (fgets(root, PATH_MAX, fp))
			root[strcspn(root, "\n")] = '\0';
		pclose(fp);
	}

	if (!*root && home && (len = xstrlen(home) - 1)
	    && !strncmp(path, home, len) && (path[len] == '/' || !path[len])) {
		mkpath(home, ".dotfiles", dotfiles);
		if (!access(dotfiles, F_OK))
			xstrsncpy(root, home, PATH_MAX);
	}

	return *root ? root : NULL;
}

static void get_git_tracked(const char *path)
{
#define GIT_LS_ARGS " ls-files -z . 2>/dev/null"
	/* $HOME and folders outside any work tree belong to the dotfiles repo */
	FILE *fp = popen((home && !xstrcmp(path, home))
			 ? GIT_DOTFILES GIT_LS_ARGS
			 : "if git rev-parse --is-inside-work-tree >/dev/null 2>&1; then git" GIT_LS_ARGS
			   "; else " GIT_DOTFILES GIT_LS_ARGS "; fi", "r");
	char *file = NULL;
	size_t size = 0, cap = ntracked = 0;

	if (!fp)
		return;

	while (getdelim(&file, &size, '\0', fp) > 0) {
		file[strcspn(file, "/")] = '\0';
		/* ls-files is sorted, so a directory's files arrive together */
		if (ntracked && !strcmp(tracked[ntracked - 1], file))
			continue;
		if (ntracked == cap)
			tracked = xrealloc(tracked, (cap += 64) * sizeof(*tracked));
		tracked[ntracked++] = xstrdup(file);
	}

	free(file);
	pclose(fp);
	if (ntracked)
		qsort(tracked, ntracked, sizeof(*tracked), namecmp);
}

static void free_git_tracked(void)
{
	while (ntracked)
		free(tracked[--ntracked]);
	free(tracked);
	tracked = NULL;
}

static void set_git_status(char status[][5], uint_t nr)
{
	for (int j = 0; j < 2; j++) {
		if (status[j][0] == ' ')
			switch (git_statuses.statuses[nr].status[j]) {
				case ' ': xstrsncpy(status[j], GIT_NON, 4); break;
				case 'M': xstrsncpy(status[j], GIT_MOD, 4); break;
				case 'A': xstrsncpy(status[j], GIT_ADD, 4); break;
				case '?': xstrsncpy(status[j], GIT_NEW, 4); break;
				case '!': xstrsncpy(status[j], GIT_IGN, 4); break;
				case 'D': xstrsncpy(status[j], GIT_DEL, 4); break;
				case 'U': xstrsncpy(status[j], GIT_UPD, 4); break;
			}
	}
	if (git_statuses.statuses[nr].status[1] != '!')
		git_statuses.show = TRUE;
}

/*
 * Replace escape characters in a string with '?'
 * Adjust string length to maxcols if > 0;
 * Max supported str length: NAME_MAX;
 */
#ifdef NOLC
static char *unescape(const char *str, uint_t maxcols)
{
	char * const wbuf = g_buf;
	char *buf = wbuf;

	xstrsncpy(wbuf, str, maxcols);

	while (*buf) {
		if (*buf <= '\x1f' || *buf == '\x7f')
			*buf = '\?';

		++buf;
	}

	return wbuf;
}
#else
static wchar_t *unescape(const char *str, uint_t maxcols)
{
	wchar_t * const wbuf = (wchar_t *)g_buf;
	wchar_t *buf = wbuf;
	size_t len = mbstowcs(wbuf, str, maxcols); /* Convert multi-byte to wide char */
	size_t lencount;

	if (len == (size_t)-1)
		len = 0;
	wbuf[len] = L'\0';

	/* Replace controls first so width accounting sees printable substitutes */
	while (*buf) {
		if (*buf <= L'\x1f' || *buf == L'\x7f')
			*buf = L'?';

		++buf;
	}

	len = wcswidth(wbuf, wcslen(wbuf));
	if ((ssize_t)len < 0)
		len = wcslen(wbuf);

	if (len >= maxcols) {
		lencount = maxcols;

		while (len > maxcols) /* Reduce wide chars one by one till it fits */
			len = wcswidth(wbuf, --lencount);

		wbuf[lencount] = L'\0'; // NOLINT
	}

	return wbuf;
}
#endif

static off_t get_size(off_t size, off_t *pval, int comp)
{
	off_t rem = *pval;
	off_t quo = rem / 10;

	if ((rem - (quo * 10)) >= 5) {
		rem = quo + 1;
		if (rem == comp) {
			++size;
			rem = 0;
		}
	} else
		rem = quo;

	*pval = rem;
	return size;
}

static char *coolsize(off_t size)
{
	const char * const U = "BKMGTPEZY";
	static char size_buf[16]; /* Buffer to hold human readable size */
	off_t rem = 0;
	size_t ret;
	int i = 0;

	while (size >= 1024) {
		rem = size & (0x3FF); /* 1024 - 1 = 0x3FF */
		size >>= 10;
		++i;
	}

	if (i == 1) {
		rem = (rem * 1000) >> 10;
		rem /= 10;
		size = get_size(size, &rem, 10);
	} else if (i == 2) {
		rem = (rem * 1000) >> 10;
		size = get_size(size, &rem, 100);
	} else if (i > 2) {
		rem = (rem * 10000) >> 10;
		size = get_size(size, &rem, 1000);
	}

	if (i > 0 && i < 6 && rem) {
		ret = xstrsncpy(size_buf, xitoa(size), 12);
		size_buf[ret - 1] = '.';

		char *frac = xitoa(rem);
		size_t toprint = i > 3 ? 3 : i;
		size_t len = xstrlen(frac);

		if (len < toprint) {
			size_buf[ret] = size_buf[ret + 1] = size_buf[ret + 2] = '0';
			xstrsncpy(size_buf + ret + (toprint - len), frac, len + 1);
		} else
			xstrsncpy(size_buf + ret, frac, 12 - ret);

		ret += toprint;
	} else {
		ret = xstrsncpy(size_buf, size ? xitoa(size) : "0", 12);
		--ret;
	}

	size_buf[ret] = U[i];
	size_buf[ret + 1] = '\0';

	return size_buf;
}

/* Convert a mode field into "ls -l" type perms field. */
static char *get_lsperms(mode_t mode)
{
	static const char * const rwx[] = {"---", "--x", "-w-", "-wx", "r--", "r-x", "rw-", "rwx"};
	static char bits[11] = {'\0'};

	switch (mode & S_IFMT) {
	case S_IFREG:
		bits[0] = '-';
		break;
	case S_IFDIR:
		bits[0] = 'd';
		break;
	case S_IFLNK:
		bits[0] = 'l';
		break;
	case S_IFSOCK:
		bits[0] = 's';
		break;
	case S_IFIFO:
		bits[0] = 'p';
		break;
	case S_IFBLK:
		bits[0] = 'b';
		break;
	case S_IFCHR:
		bits[0] = 'c';
		break;
	default:
		bits[0] = '?';
		break;
	}

	xstrsncpy(&bits[1], rwx[(mode >> 6) & 7], 4);
	xstrsncpy(&bits[4], rwx[(mode >> 3) & 7], 4);
	xstrsncpy(&bits[7], rwx[(mode & 7)], 4);

	if (mode & S_ISUID)
		bits[3] = (mode & 0100) ? 's' : 'S';  /* user executable */
	if (mode & S_ISGID)
		bits[6] = (mode & 0010) ? 's' : 'l';  /* group executable */
	if (mode & S_ISVTX)
		bits[9] = (mode & 0001) ? 't' : 'T';  /* others executable */

	return bits;
}

#ifdef ICONS_ENABLED
static struct icon get_icon(const struct entry *ent)
{
	for (size_t i = 0; i < ELEMENTS(icons_name); ++i)
		if (strcasecmp(ent->name, icons_name[i].match) == 0)
			return (struct icon){ icons_name[i].icon, icons_name[i].color };

	if (ent->flags & DIR_OR_DIRLNK)
		return dir_icon;

	char *tmp = xextension(ent->name, ent->nlen);

	if (tmp) {
		uint16_t z, k, h = icon_ext_hash(++tmp); /* ++tmp to skip '.' */
		for (k = 0; k < ICONS_PROBE_MAX; ++k) {
			z = (h + k) % ELEMENTS(icons_ext);
			if (strcasecmp(tmp, icons_ext[z].match) == 0)
				return (struct icon){ icons_ext_uniq[icons_ext[z].idx], icons_ext[z].color };
		}
	}

	/* If there's no match and the file is executable, icon that */
	if (ent->mode & 0100)
		return exec_icon;
	return file_icon;
}

static void print_icon(const struct entry *ent, const int attrs, bool sel)
{
	const struct icon icon = get_icon(ent);
	addstr(ICON_PADDING_LEFT);
	if (icon.color)
		attron(COLOR_PAIR(C_SIZ + 1 + icon.color));
	else if (attrs)
		attron(attrs);
	addstr(icon.icon);
	/* A wide glyph spills into the padding: kitty draws that half with the padding cell's
	 * attributes, so the padding keeps the glyph's (dim for ignored entries) */
	bool cap = sel && pill; /* The leading cap replaces the last padding cell */
	addnstr(ICON_PADDING_RIGHT, ICON_PADDING_RIGHT_LEN - cap);
	if (icon.color)
		attroff(COLOR_PAIR(C_SIZ + 1 + icon.color));
	else if (attrs)
		attroff(attrs);
	if (cap) { /* In the highlight's color */
		attron(attrs);
		addstr(PILL_L);
		attroff(attrs);
	}
}
#endif

/*
 * Compact time styles, fixed 12 columns.
 *   -y: DD MMM HH:MM  "19 Aug 14:32" / " 3 Jan  2023"
 *   -Y: MMM DD HH:MM  "Aug 19 14:32" / "Jan  3  2023"
 *   -Z: as -y, but DDD HH:MM ("   Thu 14:32") for entries modified today
 * English month abbreviations keep the width stable across locales.
 */
/* True if the local date of tm is today's local date */
static bool istoday(const struct tm *t)
{
	return (t->tm_year == gtoday.tm_year && t->tm_yday == gtoday.tm_yday);
}

static int daycols; /* Width of a compact time column without the clock; set by redraw() */

/* Length of a compact timestamp without the clock: DD MMM (DDD sits under MMM) or DD MMM YYYY */
static int day_len(const time_t *timep)
{
	struct tm t;

	localtime_r(timep, &t);
	return (t.tm_year == gtoday.tm_year) ? 6 : 11;
}

/* Width of the timestamp column */
static int time_cols(void)
{
	if (cfg.notime)
		return 0;
	if (cfg.compacttime)
		return cfg.noclock ? daycols : TIME_COLS_COMPACT;
	return cfg.noclock ? TIME_COLS_ISO_DAY : TIME_COLS_ISO;
}

static void print_time_compact(const struct tm *t)
{
	static const char mon[][4] = {
		"Jan", "Feb", "Mar", "Apr", "May", "Jun",
		"Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
	};
	static const char wday[][4] = {
		"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"
	};
	bool thisyear = (t->tm_year == gtoday.tm_year);

	if (cfg.todaytime && istoday(t)) {
		if (cfg.noclock)
			printw("   %-*s", daycols - 3, wday[t->tm_wday]);
		else
			printw("   %s %02d:%02d", wday[t->tm_wday], t->tm_hour, t->tm_min);
		return;
	}

	char date[16]; /* "Dec  4" or " 4 Dec" */

	if (cfg.ustime)
		snprintf(date, sizeof date, "%s %2d", mon[t->tm_mon], t->tm_mday);
	else
		snprintf(date, sizeof date, "%2d %s", t->tm_mday, mon[t->tm_mon]);

	/* Without the clock the year keeps one space; print_time() pads to the column */
	if (!thisyear)
		printw(cfg.noclock ? "%s %4d" : "%s  %4d", date, t->tm_year + 1900);
	else if (cfg.noclock)
		printw("%s%*s", date, daycols - 6, "");
	else
		printw("%s %02d:%02d", date, t->tm_hour, t->tm_min);
}

/* Entries 5 minutes young get highlighted; in -Z mode the weekday stands out, so only the clock icon shows */
static bool young_entry(const time_t *timep, const uchar_t flags)
{
	struct tm t;

	if (!(flags & FILE_YOUNG))
		return FALSE;

	localtime_r(timep, &t);
	return youngstyle == YOUNG_ICON || !(cfg.todaytime && istoday(&t));
}

static void print_time(const time_t *timep, const uchar_t flags)
{
	struct tm t;

	localtime_r(timep, &t);

	/* Reverse video for both the plain and the pill style (caps are printed by the caller) */
	bool young = youngstyle != YOUNG_NONE && youngstyle != YOUNG_ICON
		     && young_entry(timep, flags);

	if (young)
		attron(A_REVERSE);

	if (cfg.compacttime)
		print_time_compact(&t);
	else if (cfg.noclock)
		printw("%s-%02d-%02d", xitoa(t.tm_year + 1900), t.tm_mon + 1, t.tm_mday);
	else
		printw("%s-%02d-%02d %02d:%02d",
			xitoa(t.tm_year + 1900), t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min);

	if (young)
		attroff(A_REVERSE);
}

static char get_detail_ind(const mode_t mode)
{
	switch (mode & S_IFMT) {
	case S_IFDIR:  // fallthrough
	case S_IFREG:  return ' ';
	case S_IFLNK:  return '@';
	case S_IFSOCK: return '=';
	case S_IFIFO:  return '|';
	case S_IFBLK:  return 'b';
	case S_IFCHR:  return 'c';
	}
	return '?';
}

/* Note: attribute and indicator values must be initialized to 0 */
static uchar_t get_color_pair_name_ind(const struct entry *ent, char *pind, int *pattr)
{
	switch (ent->mode & S_IFMT) {
	case S_IFREG:
		if (!ent->size) {
			if (ent->mode & 0100)
				*pind = '*';
			return C_UND;
		}
		if (ent->flags & HARD_LINK) {
			if (ent->mode & 0100)
				*pind = '*';
			return C_HRD;
		}
		if (ent->mode & 0100) {
			*pind = '*';
			return C_EXE;
		}
		return C_FIL;
	case S_IFDIR:
		*pind = '/';
		if (g_state.oldcolor)
			return C_DIR;
		*pattr |= A_BOLD;
		return g_state.dirctx ? cfg.curctx + 1 : C_DIR;
	case S_IFLNK:
		if (ent->flags & DIR_OR_DIRLNK) {
			*pind = '/';
			*pattr |= g_state.oldcolor ? A_DIM : A_BOLD;
		} else {
			*pind = '@';
			if (g_state.oldcolor)
				*pattr |= A_DIM;
		}
		if (!g_state.oldcolor || cfg.showdetail)
			return (ent->flags & SYM_ORPHAN) ? C_ORP : C_LNK;
		return 0;
	case S_IFSOCK:
		*pind = '=';
		return C_SOC;
	case S_IFIFO:
		*pind = '|';
		return C_PIP;
	case S_IFBLK:
		return C_BLK;
	case S_IFCHR:
		return C_CHR;
	}

	*pind = '?';
	return C_UND;
}

#ifdef DIM_FILTERED
static void printent_name(const struct entry *ent, uint_t namecols)
{
	char * const fltr = g_ctx[cfg.curctx].c_fltr;

	/* If there's a filter string, dim matching characters */
	if (fltr[1]) {
		uchar_t matched[NAME_MAX] = {0};
		int match_attrs = A_DIM;

		/* Get match positions based on filter type */
		if (cfg.regex) {
			/* For regex, we don't dim - just print normally */
#ifndef NOLC
			addwstr(unescape(ent->name, namecols));
#else
			addstr(unescape(ent->name, MIN(namecols, ent->nlen) + 1));
#endif
		} else if (cfg.fuzzy) {
			/* Get fuzzy match positions */
			fuzzy_match_positions(fltr + 1, ent->name, matched);
#ifndef NOLC
			wchar_t * const wbuf = unescape(ent->name, namecols);
			uint_t col = 0;
			for (wchar_t *p = wbuf; *p && col < namecols; ++p, ++col) {
				if (matched[col]) {
					attron(match_attrs);
					addnwstr(p, 1);
					attroff(match_attrs);
				} else {
					addnwstr(p, 1);
				}
			}
#else
			/* Non-wide character version for fuzzy dimming */
			const char *name = unescape(ent->name, MIN(namecols, ent->nlen) + 1);
			for (uint_t i = 0; (i < namecols) && name[i]; ++i) {
				if (matched[i]) {
					attron(match_attrs);
					addch(name[i]);
					attroff(match_attrs);
				} else {
					addch(name[i]);
				}
			}
#endif
		} else {
			/* String match - dim the substring */
			string_match_positions(fltr + 1, ent->name, matched);
#ifndef NOLC
			wchar_t * const wbuf = unescape(ent->name, namecols);
			uint_t col = 0;
			for (wchar_t *p = wbuf; *p && col < namecols; ++p, ++col) {
				if (matched[col]) {
					attron(match_attrs);
					addnwstr(p, 1);
					attroff(match_attrs);
				} else {
					addnwstr(p, 1);
				}
			}
#else
			/* Non-wide character version for string dimming */
			const char *name = unescape(ent->name, MIN(namecols, ent->nlen) + 1);
			for (uint_t i = 0; (i < namecols) && name[i]; ++i) {
				if (matched[i]) {
					attron(match_attrs);
					addch(name[i]);
					attroff(match_attrs);
				} else {
					addch(name[i]);
				}
			}
#endif
		}
	} else {
		/* No filter or filter not active - print normally */
#ifndef NOLC
		addwstr(unescape(ent->name, namecols));
#else
		addstr(unescape(ent->name, MIN(namecols, ent->nlen) + 1));
#endif
	}
}
#else
/* Without dimming support, just print the name normally */
static inline void printent_name(const struct entry *ent, uint_t namecols)
{
#ifndef NOLC
	addwstr(unescape(ent->name, namecols));
#else
	addstr(unescape(ent->name, MIN(namecols, ent->nlen) + 1));
#endif
}
#endif

static int sizecols; /* Width of the size column, 0 when it shows nothing; set by redraw() */
static int namepad; /* Columns around the name, details included, as adjust_cols() last counted them */

/* Text of the size column: the size, a file type indicator or nothing if hidden */
static const char *detail_size(const struct entry *ent)
{
	static char ind[2];
	mode_t type = ent->mode & S_IFMT;

	/* A size calculated by D shows even where I hides directory sizes, until I is pressed */
	if ((type == S_IFDIR && cfg.nodirsize && (!ent->dusz || cfg.hidedusz)) || (type == S_IFREG && cfg.nosize))
		return "";
	if (type == S_IFREG || type == S_IFDIR)
		return coolsize(cfg.blkorder ? (blkcnt_t)ent->blocks << blk_shift : ent->size);
	ind[0] = get_detail_ind(ent->mode);
	return ind;
}

/* Width of a name in cells */
static int name_width(const char *name)
{
	for (const char *p = name; *p; ++p)
		if ((uchar_t)*p >= 0x80) {
			wchar_t w[NAME_MAX + 1];
			size_t n = mbstowcs(w, name, NAME_MAX);
			int cols;

			if (n == (size_t)-1)
				break;
			w[n] = L'\0';
			cols = wcswidth(w, n);
			return (cols >= 0) ? cols : (int)n;
		}

	return (int)xstrlen(name);
}

/* Fit the size column, and the day-only time column, to the longest entry */
static void set_fitcols(void)
{
	if (fitcount == ndents)
		return;
	fitcount = ndents;

	sizecols = 0;
	daycols = 0;
	for (int r = 0; r < ndents; ++r) {
		int len = (int)xstrlen(detail_size(&pdents[r]));

		if (len > sizecols)
			sizecols = len;

		len = day_len(&pdents[r].sec);
		if (len > daycols)
			daycols = len;
	}
}

/* Columns the entries from first to end need, plus one: what may be left to a preview */
static int list_width(int first, int end)
{
	int widest = 0;

	for (int i = first; i < end; ++i)
		widest = MAX(widest, name_width(pdents[i].name));

	return namepad + widest + 1;
}

/* A young pill ends in a cap which needs a cell of its own after the time */
static int capcols(void)
{
	return !cfg.notime && youngstyle == YOUNG_PILL && pills_on();
}

static bool hovermark = TRUE; /* NNN_HOVERMARK=0 hides the marker */

/* The marker gets a column of its own when a clock or a young pill cap uses the cell before the time */
static int markcols(void)
{
	return !cfg.notime && hovermark && !g_state.oldcolor
	       && (youngstyle == YOUNG_ICON || (youngstyle == YOUNG_PILL && pill));
}

/* A blank after the clock lets the terminal draw it two cells wide, on every row alike */
static int iconcols(void)
{
	return !cfg.notime && youngstyle == YOUNG_ICON && !g_state.oldcolor;
}

static void printent(int pdents_index, uint_t namecols, bool sel)
{
	const struct entry *ent = &pdents[pdents_index];
	char ind = '\0';
	int attrs;

	/* Git ignored (default, not NNN_GITIGNORE=mark): the whole line is dim italic, never bold */
	bool ign = ent->flags & FILE_IGNORED;
	int dim = ign ? (A_DIM | A_ITALIC) : 0;

	/* The old color scheme colors the whole line of a directory */
	if (g_state.oldcolor) {
		if (ent->flags & DIR_OR_DIRLNK)
			attron(COLOR_PAIR(cfg.curctx + 1) | A_BOLD);
		else
			attroff(COLOR_PAIR(cfg.curctx + 1) | A_BOLD);
	}

	if (cfg.showdetail) {
		int type = ent->mode & S_IFMT;
		const char *sz = detail_size(ent);

		/* Rounded caps replace the spaces around the time */
		bool ypill = capcols() && young_entry(&ent->sec, ent->flags);

		/* The clock takes the cell before the time, followed by the blank of iconcols() */
		bool yicon = iconcols()
			     && young_entry(&ent->sec, ent->flags);

		if (markcols())
			addch(' ');
		if (!ypill && !yicon)
			addch(' ');
		attrs = g_state.oldcolor ? A_DIM : (fcolors[C_MIS] ? COLOR_PAIR(C_MIS) : 0);
		attrs |= dim;
		/* Time and size colors fall back to the details color */
		int tattrs = (!g_state.oldcolor && fcolors[C_TIM]) ? (int)COLOR_PAIR(C_TIM) | dim : attrs;
		int sattrs = (!g_state.oldcolor && fcolors[C_SIZ]) ? (int)COLOR_PAIR(C_SIZ) | dim : attrs;
		/* A directory's own size (st_size) says little: dim it; D and du-sort totals stay normal */
		if (type == S_IFDIR && !cfg.blkorder && !ent->dusz)
			sattrs |= A_DIM;

		/* Print details */
		if (tattrs)
			attron(tattrs);
		if (ypill)
			addstr(PILL_L);
		else if (yicon)
			addstr(CLOCK_ICON);
		if (iconcols()) /* A braille blank looks empty but keeps the icon one cell wide */
			addstr("\xe2\xa0\x80");
		if (!cfg.notime)
			print_time(&ent->sec, ent->flags);
		if (ypill)
			addstr(PILL_R);
		if (tattrs)
			attroff(tattrs);

		if (capcols() && !ypill)
			addch(' ');

		if (!cfg.noperms) {
			char perms[PERM_COLS + 1] = {(char)('0' + ((ent->mode >> 6) & 7)),
					(char)('0' + ((ent->mode >> 3) & 7)),
					(char)('0' + (ent->mode & 7)), '\0'};

			if (attrs)
				attron(attrs);
			printw("%*s%s", COL_GAP, "", perms);
			if (attrs)
				attroff(attrs);
		}

		if (sizecols) {
			if (sattrs)
				attron(sattrs);
			printw("%*s%*s", COL_GAP, "", sizecols, sz);
			if (sattrs)
				attroff(sattrs);
		}
		/* The marker cell separates the name; the git status needs its own space */
		if (git_statuses.show)
			addch(' ');
	}

	if (g_state.showlines) {
		ptrdiff_t rel_num = pdents_index - cur;
		if (dim)
			attron(dim);
		printw(rel_num == 0 ? "%4td" : "%+4td", rel_num);
		if (dim)
			attroff(dim);
	}

	attrs = 0;

	uchar_t color_pair = get_color_pair_name_ind(ent, &ind, &attrs);

	if (ign) {
		attrs &= ~A_BOLD;
		attrs |= sel ? A_ITALIC : dim; /* the cursor pill stays italic only */
	}

	if (git_statuses.show && (cfg.showdetail || cfg.normalgit)) {
		if (dim)
			attron(dim);
		printw("%*s%s%s", (cfg.normalgit && !cfg.showdetail) ? 1 : 0, "",
				ent->git_status[0], ent->git_status[1]);
		if (dim)
			attroff(dim);
	}

	addch((ent->flags & FILE_SELECTED) ? '+' | A_REVERSE : ' ');

	if (!g_state.oldcolor) {
		if (ent->flags & FILE_MISSING)
			color_pair = C_MIS;
		if (color_pair && fcolors[color_pair])
			attrs |= COLOR_PAIR(color_pair);
#ifdef ICONS_ENABLED
		print_icon(ent, attrs, sel);
#endif
	}

	if (sel)
		attrs |= A_REVERSE;
	if (attrs)
		attron(attrs);
	if (!ind)
		++namecols;

	printent_name(ent, namecols);

	if (sel && pills_on()) {
		/* Indicator stays inside the highlight; trailing cap in its color */
		if (ind)
			addch(ind);
		attroff(attrs);
		if (getcurx(stdscr) < xcols) {
			attrs &= ~A_REVERSE;
			attron(attrs);
			addstr(PILL_R);
			attroff(attrs);
		}
		return;
	}

	if (attrs)
		attroff(attrs);
	if (ind)
		addch(ind);
	if (pills_on())
		clrtoeol(); /* Erase a trailing cap left by an earlier highlight */
}

/**
 * Sets the global cfg variable and restores related state to match the new
 * cfg.
 */
static void setcfg(settings newcfg)
{
	cfg = newcfg;
	/* Synchronize the global function pointers to match the new cfg. */
	entrycmpfn = cfg.reverse ? &reventrycmp : &entrycmp;
	namecmpfn = cfg.version ? &xstrverscasecmp : &xstricmp;
	filterfn = cfg.regex ? &visible_re : (cfg.fuzzy ? &visible_fuzzy : &visible_str);
}

static void savecurctx(char *path, char *curname, int nextctx)
{
	settings tmpcfg = cfg;
	context *ctxr = &g_ctx[nextctx];

	if (g_state.closedctx == nextctx)
		g_state.closedctx = CTX_INVALID;

	/* Save the last context number before switching to the new context */
	g_state.lastctx = cfg.curctx;

	/* Save current context */
	if (curname)
		xstrsncpy(g_ctx[tmpcfg.curctx].c_name, curname, NAME_MAX + 1);
	else
		g_ctx[tmpcfg.curctx].c_name[0] = '\0';

	g_ctx[tmpcfg.curctx].c_cfg = tmpcfg;

	if (ctxr->c_cfg.ctxactive) { /* Switch to saved context */
		tmpcfg = ctxr->c_cfg;
		/* Skip ordering an open context */
		if (order) {
			cfgsort[CTX_MAX] = cfgsort[nextctx];
			cfgsort[nextctx] = '0';
		}
	} else { /* Set up a new context from current context */
		ctxr->c_cfg.ctxactive = 1;
		xstrsncpy(ctxr->c_path, path, PATH_MAX);
		ctxr->c_last[0] = ctxr->c_name[0] = ctxr->c_fltr[0] = ctxr->c_fltr[1] = '\0';
		ctxr->c_cfg = tmpcfg;
		/* If already in an ordered dir, clear ordering for the new context and let it order */
		if (cfgsort[cfg.curctx] == 'z')
			cfgsort[nextctx] = 'z';
	}

	tmpcfg.curctx = nextctx;
	setcfg(tmpcfg);
}

#ifndef NOSSN
static void save_session(const char *sname, int *presel)
{
	int fd, i;
	session_header_t header = {0};
	bool status = FALSE;
	char ssnpath[PATH_MAX];
	char spath[PATH_MAX];

	header.ver = SESSIONS_VERSION;

	for (i = 0; i < CTX_MAX; ++i) {
		if (g_ctx[i].c_cfg.ctxactive) {
			if (cfg.curctx == i && ndents)
				/* Update current file name, arrows don't update it */
				xstrsncpy(g_ctx[i].c_name, pdents[cur].name, NAME_MAX + 1);
			header.pathln[i] = MIN(xstrlen(g_ctx[i].c_path), PATH_MAX) + 1;
			header.lastln[i] = MIN(xstrlen(g_ctx[i].c_last), PATH_MAX) + 1;
			header.nameln[i] = MIN(xstrlen(g_ctx[i].c_name), NAME_MAX) + 1;
			header.fltrln[i] = REGEX_MAX;
		}
	}

	mkpath(cfgpath, toks[TOK_SSN], ssnpath);
	mkpath(ssnpath, sname, spath);

	fd = open(spath, O_CREAT | O_WRONLY | O_TRUNC, S_IWUSR | S_IRUSR);
	if (fd == -1) {
		printwait(messages[MSG_SEL_MISSING], presel);
		return;
	}

	if ((write(fd, &header, sizeof(header)) != (ssize_t)sizeof(header))
		|| (write(fd, &cfg, sizeof(cfg)) != (ssize_t)sizeof(cfg)))
		goto END;

	for (i = 0; i < CTX_MAX; ++i)
		if ((write(fd, &g_ctx[i].c_cfg, sizeof(settings)) != (ssize_t)sizeof(settings))
			|| (write(fd, &g_ctx[i].color, sizeof(uint_t)) != (ssize_t)sizeof(uint_t))
			|| (header.nameln[i] > 0
			    && write(fd, g_ctx[i].c_name, header.nameln[i]) != (ssize_t)header.nameln[i])
			|| (header.lastln[i] > 0
			    && write(fd, g_ctx[i].c_last, header.lastln[i]) != (ssize_t)header.lastln[i])
			|| (header.fltrln[i] > 0
			    && write(fd, g_ctx[i].c_fltr, header.fltrln[i]) != (ssize_t)header.fltrln[i])
			|| (header.pathln[i] > 0
			    && write(fd, g_ctx[i].c_path, header.pathln[i]) != (ssize_t)header.pathln[i]))
			goto END;

	status = TRUE;

END:
	close(fd);

	if (!status)
		printwait(messages[MSG_FAILED], presel);
}

static bool load_session(const char *sname, char **path, char **lastdir, char **lastname, bool restore)
{
	int fd, i = 0;
	session_header_t header;
	bool has_loaded_dynamically = !(sname || restore);
	bool status = (sname && g_state.picker); /* Picker mode with session program option */
	char ssnpath[PATH_MAX];
	char spath[PATH_MAX];

	mkpath(cfgpath, toks[TOK_SSN], ssnpath);

	if (!restore) {
		if (!sname || !sname[0])
			sname = xreadline(NULL, messages[MSG_SSN_NAME]);
		if (!sname[0])
			return FALSE;

		mkpath(ssnpath, sname, spath);

		/* If user is explicitly loading the "last session", skip auto-save */
		if ((sname[0] == '@') && !sname[1])
			has_loaded_dynamically = FALSE;
	} else
		mkpath(ssnpath, "@", spath);

	if (has_loaded_dynamically)
		save_session("@", NULL);

	fd = open(spath, O_RDONLY, S_IWUSR | S_IRUSR);
	if (fd == -1) {
		if (!status) {
			printmsg(messages[MSG_SEL_MISSING]);
			xdelay(XDELAY_INTERVAL_MS);
		}
		return FALSE;
	}

	status = FALSE;

	if ((read(fd, &header, sizeof(header)) != (ssize_t)sizeof(header))
		|| (header.ver != SESSIONS_VERSION)
		|| (read(fd, &cfg, sizeof(cfg)) != (ssize_t)sizeof(cfg)))
		goto END;

	g_ctx[cfg.curctx].c_name[0] = g_ctx[cfg.curctx].c_last[0]
		= g_ctx[cfg.curctx].c_fltr[0] = g_ctx[cfg.curctx].c_fltr[1] = '\0';

	for (; i < CTX_MAX; ++i)
		if ((header.nameln[i] > (NAME_MAX + 1))
			|| (header.lastln[i] > PATH_MAX)
			|| (header.fltrln[i] > REGEX_MAX)
			|| (header.pathln[i] > PATH_MAX)
			|| (read(fd, &g_ctx[i].c_cfg, sizeof(settings)) != (ssize_t)sizeof(settings))
			|| (read(fd, &g_ctx[i].color, sizeof(uint_t)) != (ssize_t)sizeof(uint_t))
			|| (read(fd, g_ctx[i].c_name, header.nameln[i]) != (ssize_t)header.nameln[i])
			|| (read(fd, g_ctx[i].c_last, header.lastln[i]) != (ssize_t)header.lastln[i])
			|| (read(fd, g_ctx[i].c_fltr, header.fltrln[i]) != (ssize_t)header.fltrln[i])
			|| (read(fd, g_ctx[i].c_path, header.pathln[i]) != (ssize_t)header.pathln[i]))
			goto END;

	*path = g_ctx[cfg.curctx].c_path;
	*lastdir = g_ctx[cfg.curctx].c_last;
	*lastname = g_ctx[cfg.curctx].c_name;
	/* Set correct sort and filter options */
	set_sort_flags('\0');
	filterfn = cfg.regex ? &visible_re : (cfg.fuzzy ? &visible_fuzzy : &visible_str);
	xstrsncpy(curssn, sname ? sname : "@", NAME_MAX);
	status = TRUE;

END:
	close(fd);

	if (!status) {
		printmsg(messages[MSG_FAILED]);
		xdelay(XDELAY_INTERVAL_MS);
	} else if (restore)
		unlink(spath);

	return status;
}
#endif

static char get_free_ctx(void)
{
	uchar_t r = cfg.curctx;

	do
		r = (r + 1) & ~CTX_MAX;
	while (g_ctx[r].c_cfg.ctxactive && (r != cfg.curctx));

	return (char)r;
}

/* ctx is absolute: 1 to 4, + for smart context */
static void set_smart_ctx(int ctx, char *nextpath, char **path, char *file, char **lastname, char **lastdir)
{
	if (ctx == '+') /* Get smart context */
		ctx = get_free_ctx() + 1;

	if (ctx == 0 || ctx == cfg.curctx + 1) { /* Same context */
		clearfilter();
		xstrsncpy(*lastdir, *path, PATH_MAX);
		xstrsncpy(*path, nextpath, PATH_MAX);
	} else { /* New context */
		--ctx;
		/* Deactivate the new context and build from scratch */
		g_ctx[ctx].c_cfg.ctxactive = 0;
		DPRINTF_S(nextpath);
		savecurctx(nextpath, file, ctx);
		*path = g_ctx[ctx].c_path;
		*lastdir = g_ctx[ctx].c_last;
		*lastname = g_ctx[ctx].c_name;
	}
}

static bool handle_cur_move(enum action sel)
{
	bool ret = TRUE;

	if (sel == SEL_NEXT) {
		if (cfg.rollover || (cur != ndents - 1))
			move_cursor_next();
	} else if (sel == SEL_PREV) {
		if (cfg.rollover || cur)
			move_cursor((cur + ndents - 1) % ndents, 0);
	} else
		ret = FALSE;

	/* Browse loop is paused under the popup; FIFO already follows cur */
	if (ret) {
		g_state.move = 1;
		redraw(g_ctx[cfg.curctx].c_path);
		statusbar(g_ctx[cfg.curctx].c_path);
		wnoutrefresh(stdscr); /* Queued: drawn with the next popup in one update, no flash between */
	}

	return ret;
}

/*
 * This function does one of the following depending on the values of `fdout` and `page`:
 *  1) fdout == -1 && !page: Write up to CMD_LEN_MAX bytes of command output into g_buf
 *  2) fdout == -1 && page: Create a temp file, write full command output into it and show in pager.
 *  3) fdout != -1 && !page: Write full command output into fdout.
 *  4) fdout != -1 && page: Don't use! Returns FALSE.
 *
 * g_buf is modified only in case 1.
 * g_tmpfpath is modified only in case 2.
 */
static bool get_output(char *command, char *arg1, char *arg2, int fdout, bool page)
{
	pid_t pid;
	int pipefd[2];
	int index = 0, flags;
	bool ret = FALSE;
	bool have_file = fdout != -1;
	int cmd_in_fd = -1;
	int cmd_out_fd = -1;

	if (!command || !*command)
		return ret;

	/*
	 * In this case the logic of the function dictates that we should write the output of the command
	 * to `fd` and show it in the pager. But since we didn't open the file descriptor we have no right
	 * to close it, the caller must do it. We don't even know the path to pass to the pager and
	 * it's a real hassle to get it. In general this just invites problems so we are blocking it.
	 */
	if (have_file && page) {
		DPRINTF_S("invalid get_ouptput() call");
		return ret;
	}

	/* Setup file descriptors for child command */
	if (page) {
		// Case 2
		fdout = create_tmp_file();
		if (fdout == -1)
			return ret;

		cmd_in_fd = STDIN_FILENO;
		cmd_out_fd = fdout;
	} else if (have_file) {
		// Case 3
		cmd_in_fd = STDIN_FILENO;
		cmd_out_fd = fdout;
	} else {
		// Case 1
		if (pipe(pipefd) == -1)
			errexit();

		for (index = 0; index < 2; ++index) {
			/* Get previous flags */
			flags = fcntl(pipefd[index], F_GETFL, 0);

			/* Set bit for non-blocking flag */
			flags |= O_NONBLOCK;

			/* Change flags on fd */
			fcntl(pipefd[index], F_SETFL, flags);
		}

		cmd_in_fd = pipefd[0];
		cmd_out_fd = pipefd[1];
	}

	/* Tokenize the command into an array */
	char *argv[EXEC_ARGS_MAX] = {0};
	char *cmd = parseargs(command, argv, &index);
	if (!cmd)
		return ret;

	if (arg1)
		argv[index++] = arg1;

	if (arg2)
		argv[index] = arg2;

	int spawn_status = spawn_redirected(*argv, argv, cmd_in_fd, cmd_out_fd, &pid);
	if (spawn_status != 0) {
		free(cmd);
		return ret;
	}

	/* In parent */
	waitpid(pid, NULL, 0);

	free(cmd);

	/* Do what each case should do */
	if (page) {
		// Case 2
		close(fdout);

		spawn(pager, g_tmpfpath, NULL, NULL, F_CLI | F_TTY);

		unlink(g_tmpfpath);
		return TRUE;
	}

	if (have_file)
		return TRUE; // Case 3

	// Case 1
	if (read(pipefd[0], g_buf, CMD_LEN_MAX - 1) > 0)
		ret = TRUE;

	close(pipefd[0]);
	close(pipefd[1]);
	return ret;
}

/*
 * Helper function to run numcmds commands and capture the output in a content buffer
 */
static bool buffer_command_output(char * const cmds[], char *arg1, char *arg2, size_t numcmds, char **content_out, size_t *content_len_out)
{
	int pipefd[2];
	if (pipe(pipefd) == -1)
		return FALSE;

	/* Execute all commands sequentially, writing to pipe */
	for (size_t i = numcmds; i > 0; --i) {
		char *command = cmds[i - 1];
		if (!command || !*command)
			continue;

		char *argv[EXEC_ARGS_MAX] = {0};
		int index = 0;
		char *cmd = parseargs(command, argv, &index);
		if (!cmd)
			continue;

		if (arg1)
			argv[index++] = arg1;
		if (arg2)
			argv[index] = arg2;

		pid_t pid;
		int spawn_status = spawn_redirected(*argv, argv, pipefd[0], pipefd[1], &pid);
		if (spawn_status == 0)
			waitpid(pid, NULL, 0);
		free(cmd);
	}

	close(pipefd[1]);

	/* Read directly from pipe into buffer */
	size_t content_size = (size_t) SIZE_8KB;
	size_t content_len = 0;
	char read_buf[SIZE_8KB];

	char *content = malloc(content_size);
	if (!content) {
		close(pipefd[0]);
		return FALSE;
	}

	while (content_len < (size_t) SIZE_16MB) {
		ssize_t nread = read(pipefd[0], read_buf, sizeof(read_buf));
		if (nread <= 0)
			break;

		/* Grow buffer if needed (always reserve space for null terminator) */
		if (content_len + nread + 1 > content_size) {
			size_t new_size = content_size;
			do {
				new_size *= 2;
			} while (new_size < content_len + nread + 1);

			char *new_content = realloc(content, new_size);

			if (!new_content) {
				free(content);
				close(pipefd[0]);
				return FALSE;
			}
			content = new_content;
			content_size = new_size;
		}

		memcpy(content + content_len, read_buf, nread);
		content_len += nread;
	}

	close(pipefd[0]);

	if (content_len == 0) {
		free(content);
		return FALSE;
	}

	content[content_len] = '\0'; // NOLINT
	*content_out = content;
	*content_len_out = content_len;
	return TRUE;
}

/* Footer entry of a floating window as a pill; def uses the message color, others the context color */
static int fw_pill_width(const char *key, const char *label)
{
	return (int)xstrlen(key) + 1 + (int)xstrlen(label) + (pills_on() ? 2 : 0) + 1;
}

static void fw_pill(WINDOW *win, const char *key, const char *label, bool def)
{
	int pair = (def && msgcolor) ? C_MSG : cfg.curctx + 1;

	wattron(win, COLOR_PAIR(pair));
	if (pills_on())
		waddstr(win, PILL_L);
	wattron(win, A_REVERSE);
	if (*label) {
		waddstr(win, label);
		waddch(win, ' ');
	}
	waddstr(win, key);
	wattroff(win, A_REVERSE);
	if (pills_on())
		waddstr(win, PILL_R);
	wattroff(win, COLOR_PAIR(pair));
	waddch(win, ' ');
}

/*
 * Shows the content of a buffer in a floating window.
 * Helps with navigating the entries in the directory.
 */
static bool show_content_in_floating_window(char *content, size_t content_len, enum action *action, bool perfile)
{
	/* Count total lines once */
	int line_count = 0;
	for (size_t i = 0; i < content_len; i++) {
		if (content[i] == '\n')
			line_count++;
	}
	if (content_len > 0 && content[content_len - 1] != '\n')
		line_count++;

	int max_line_width = 0; /* Maximum line width in content */
	char *line_ptr = content;
	while (line_ptr < content + content_len) {
		char *next = strchr(line_ptr, '\n');
		size_t line_len = next ? (size_t)(next - line_ptr) : content_len - (line_ptr - content);
		if (line_len > (size_t)max_line_width)
			max_line_width = (int)line_len;
		if (next)
			line_ptr = next + 1;
		else
			break;
	}

	const char *fkey[4], *flabel[4];
	int nfooter = 0, footer_width = 0;

	if (fw_confirm) {
		fkey[nfooter] = "Enter";
		flabel[nfooter++] = "Edit";
	} else if (fw_yesno) {
		fkey[nfooter] = "y";
		flabel[nfooter++] = fw_yes_label;
	}
	if (fw_pick) {
		fkey[nfooter] = "Enter";
		flabel[nfooter++] = "Run";
		fkey[nfooter] = "^F";
		flabel[nfooter++] = "Folder";
	}
	fkey[nfooter] = fw_yesno ? "n/q/Esc" : (fw_pick ? "Esc" : "q/Esc");
	flabel[nfooter++] = (fw_confirm || fw_yesno) ? "Cancel" : "Close";
	if (perfile) {
		fkey[nfooter] = "n/j";
		flabel[nfooter++] = "Next";
		fkey[nfooter] = "p/k";
		flabel[nfooter++] = "Prev";
	}
	for (int i = 0; i < nfooter; i++)
		footer_width += fw_pill_width(fkey[i], flabel[i]);

	/* Calculate window dimensions */
	int win_height = MIN(20, xlines - 4);
	int win_width = (xcols * 3) / 4; /* 75% of terminal width */

	/* Messages (not per-file popups) shrink to fit their content and footer */
	if (!perfile) {
		int title_width = fw_title ? (int)xstrlen(fw_title) + 6 : 0;
		int fit_width = MAX(MAX(max_line_width, footer_width) + 4, title_width);
		int fit_height = line_count + 4; /* border, blank, content, spare row, footer */

		win_width = MIN(win_width, fit_width);
		win_height = MIN(win_height, fit_height);
	}

	/* Ensure minimum window size */
	if (win_height < 5)
		win_height = 5;
	if (win_width < 20)
		win_width = 20;

	int start_y = (xlines - win_height) / 2;
	int start_x = (xcols - win_width) / 2;

	/* Create floating window */
	WINDOW *win = newwin(win_height, win_width, start_y, start_x);
	if (!win)
		return FALSE;

	bool hadimg = imgshown || imgpending;

	img_clear(); /* It would cover the popup */
	refresh();
	keypad(win, TRUE); /* Enable special keys */

	/* Rounded corners: top-left, top-right, bottom-left, bottom-right */
	static const wchar_t corner_ch[4][2] = {L"\x256d", L"\x256e", L"\x2570", L"\x256f"};
	cchar_t corner[4];

	for (int i = 0; i < 4; i++)
		setcchar(&corner[i], corner_ch[i], A_NORMAL, 0, NULL);

	/* Display content with scrolling */
	int max_lines = win_height - 3; /* Account for border and help line */
	int shown = max_lines - 1; /* Content starts on the third row */
	int max_display_width = win_width - 2; /* Account for border */
	int scroll_offset = 0;
	int hscroll_offset = 0; /* Horizontal scroll offset */
	int ret, x;
	wint_t ch;
	bool done = FALSE, entered = FALSE;
	bool dialog = fw_confirm || fw_yesno;
	/* Popups with more than Close show just a ? pill until ? is pressed */
	bool toggle = !dialog && !fw_pick && nfooter > 1;
	bool hints = !toggle;

	while (!done) {
		werase(win);
		wborder_set(win, WACS_VLINE, WACS_VLINE, WACS_HLINE, WACS_HLINE,
			    &corner[0], &corner[1], &corner[2], &corner[3]);

		wattron(win, A_BOLD);
		if (!perfile && fw_title) {
			mvwaddch(win, 0, 2, ' ');
			waddnstr(win, fw_title, max_display_width - 4);
			waddch(win, ' ');
		}

		if (perfile && ndents)
		{
			mvwaddch(win, 0, 2, ' ');
			waddstr(win, xitoa(cur + 1));
			waddch(win, '/');
			waddstr(win, xitoa(ndents));
			waddch(win, ' ');
			getyx(win, ret, x); // ret is used as a dummy
			waddnstr(win, pdents[cur].name, max_display_width - x - 1);
			waddch(win, ' ');
		}
		wattroff(win, A_BOLD);

		if (fw_pick) { /* Keep the highlighted row in view */
			fw_sel = MAX(1, MIN(fw_sel, line_count - 1));
			scroll_offset = MIN(scroll_offset, fw_sel - 1);
			scroll_offset = MAX(scroll_offset, fw_sel - shown + 1);
		}

		/* Skip to scroll offset */
		char *line_start = content;
		for (int i = 0; i < scroll_offset && line_start < content + content_len; i++) {
			char *next = strchr(line_start, '\n');
			if (!next)
				break;
			line_start = next + 1;
		}

		/* Display visible lines */
		char *current = line_start;
		int display_line = 2; // Add a blank line, if possible (long file names can be multiline

		while (display_line <= max_lines && current < content + content_len) {
			char *next = strchr(current, '\n');
			size_t line_len = next ? (size_t)(next - current) : content_len - (current - content);

			/* Apply horizontal scrolling */
			char *display_start = current;
			size_t display_len = line_len;

			if (hscroll_offset > 0 && (size_t)hscroll_offset < line_len) {
				display_start = current + hscroll_offset;
				display_len = line_len - hscroll_offset;
			}

			/* Truncate if still too long for display */
			if (display_len > (size_t)max_display_width) {
				mvwaddnstr(win, display_line, 1, display_start, max_display_width);
			} else {
				mvwaddnstr(win, display_line, 1, display_start, display_len);
			}

			if (next) {
				current = next + 1;
				display_line++;
			} else {
				break;
			}
		}

		if (fw_pick)
			mvwchgat(win, 2 + fw_sel - scroll_offset, 1, max_display_width, A_REVERSE,
				 (short)(cfg.curctx + 1), NULL);

		/* Show vertical scroll indicators if needed */
		if (line_count > shown) {
			if (scroll_offset > 0)
				mvwaddstr(win, 1, win_width - 2, FW_UP);
			if (scroll_offset + shown < line_count)
				mvwaddstr(win, max_lines, win_width - 2, FW_DOWN);
		}

		/* Show horizontal scroll indicators if needed */
		if (max_line_width > max_display_width) {
			if (hscroll_offset > 0)
				mvwaddstr(win, max_lines + 1, 1, FW_LEFT);
			if (hscroll_offset + max_display_width < max_line_width)
				mvwaddstr(win, max_lines + 1, win_width - 2, FW_RIGHT);
		}

		/* Show help hint */
		wmove(win, win_height - 1, 2); /* Aligned with the header */
		if (hints) {
			for (int i = 0; i < nfooter; i++)
				fw_pill(win, fkey[i], flabel[i], dialog && i == 0);
		} else
			fw_pill(win, "?", "Help", FALSE);

		wrefresh(win);

		/* Get user input from window */
		ret = get_wch(&ch);
		if (ret == ERR)
			continue;

		if (fw_pick) {
			int step = 0;

			if (ret == KEY_CODE_YES) {
				switch (ch) {
				case KEY_UP: step = -1; break;
				case KEY_DOWN: step = 1; break;
				case KEY_PPAGE: step = -max_lines; break;
				case KEY_NPAGE: step = max_lines; break;
				case KEY_HOME: step = -line_count; break;
				case KEY_END: step = line_count; break;
				}
			}

			if (step) {
				fw_sel += step; /* Clamped when drawn */
				continue;
			}

			if (ret != KEY_CODE_YES || (ch != KEY_LEFT && ch != KEY_RIGHT)) {
				if (ch == '\n' || (ret == KEY_CODE_YES && ch == KEY_ENTER))
					fw_key = '\r';
				else if (ret == KEY_CODE_YES) /* Resize, mouse, function keys */
					fw_key = ESC;
				else
					fw_key = ch;
				break;
			}
		}

		switch (ch) {
		case 'q':
		case ESC:
			done = TRUE;
			break;
		case '?':
			if (toggle)
				hints = !hints;
			break;
		case '\n':
		case '\r':
		case KEY_ENTER:
			if (fw_confirm) {
				entered = TRUE;
				done = TRUE;
			}
			break;
		case 'y':
		case 'Y':
			if (fw_yesno) {
				entered = TRUE;
				done = TRUE;
			}
			break;
		case KEY_DOWN:
			if (!(perfile && action && line_count <= shown)) {
				if (scroll_offset + shown < line_count)
					scroll_offset++;
				break;
			} /* Nothing to scroll: Down picks the next file */
			// fallthrough
		case 'j':
		case 'n':
			if (fw_yesno) {
				done = TRUE;
				break;
			}
			if (perfile && action) {
				*action = SEL_NEXT;
				done = TRUE;
			}
			break;
		case KEY_UP:
			if (!(perfile && action && line_count <= shown)) {
				if (scroll_offset > 0)
					scroll_offset--;
				break;
			} /* Nothing to scroll: Up picks the previous file */
			// fallthrough
		case 'k':
		case 'p':
			if (perfile && action) {
				*action = SEL_PREV;
				done = TRUE;
			}
			break;
		case KEY_PPAGE:
			scroll_offset = MAX(0, scroll_offset - shown);
			break;
		case KEY_NPAGE:
			scroll_offset = MAX(0, MIN(line_count - shown, scroll_offset + shown));
			break;
		case KEY_HOME:
			scroll_offset = 0;
			break;
		case KEY_END:
			scroll_offset = MAX(0, line_count - shown);
			break;
		case KEY_LEFT:
			if (hscroll_offset > 0)
				hscroll_offset = MAX(0, hscroll_offset - 10);
			break;
		case KEY_RIGHT:
			if (max_line_width > max_display_width)
				hscroll_offset = MIN(max_line_width - max_display_width, hscroll_offset + 10);
			break;
#ifdef KEY_RESIZE
		case KEY_RESIZE:
			done = TRUE;
			break;
#endif
		default:
			break;
		}
	}

	delwin(win);
	imgpending = hadimg;
	if (perfile && action && (*action == SEL_NEXT || *action == SEL_PREV))
		return TRUE; /* The next popup repaints everything at once */
	/* Force stdscr back onto the terminal so a later endwin/refresh
	 * (e.g. spawning the editor) does not restore this popup. */
	redrawwin(stdscr);
	refresh();
	return (fw_confirm || fw_yesno) ? entered : TRUE;
}

/*
 * Follows the stat(1) output closely
 * Displays output in a floating ncurses window
 */
static bool show_stats(char *pathbuf, char *dir)
{
	char *content = NULL;
	size_t content_len = 0;
	enum action action;
	bool ret;

	char * const cmds[] = {
#ifdef FILE_MIME_OPTS
		("file " FILE_MIME_OPTS),
#endif
		"file -b",
#if defined(__APPLE__)
		(access("/opt/homebrew/opt/coreutils/libexec/gnubin/stat", X_OK) == 0)
			? "/opt/homebrew/opt/coreutils/libexec/gnubin/stat"
			: "/usr/bin/stat -x",
#elif defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__DragonFly__)
		"stat -x",
#else
		"stat",
#endif
	};

	do {
		mkpath(dir, pdents[cur].name, pathbuf);

		if (!buffer_command_output(cmds, pathbuf, NULL, ELEMENTS(cmds), &content, &content_len)) {
			ret = FALSE;
			break;
		}

		action = SEL_MAX;

		ret = show_content_in_floating_window(content, content_len, &action, TRUE);

		free(content);
		content = NULL;
		content_len = 0;

		if (!ret)
			break;
	} while (handle_cur_move(action));

	return ret;
}

static bool xchmod(char *pathbuf, char *dir)
{
	struct stat sb;
	mode_t mode;
	int fd;

	mkpath(dir, pdents[cur].name, pathbuf);

#ifdef O_NOFOLLOW
	fd = open(pathbuf, O_RDONLY | O_NOFOLLOW);
#else
	fd = open(pathbuf, O_RDONLY);
#endif
	if (fd == -1)
		return FALSE;

	if (fstat(fd, &sb) == -1) {
		close(fd);
		return FALSE;
	}

	mode = sb.st_mode;

	/* (Un)set (S_IXUSR | S_IXGRP | S_IXOTH) */
	(0100 & mode) ? (mode &= ~0111) : (mode |= 0111);

	if (fchmod(fd, mode) == 0) {
		close(fd);
		pdents[cur].mode = mode;
		return TRUE;
	}

	close(fd);
	return FALSE;
}

static size_t get_fs_info(const char *path, uchar_t type)
{
	struct statvfs svb;

	if (statvfs(path, &svb) == -1)
		return 0;

	if (type == VFS_AVAIL)
		return (size_t)svb.f_bavail << ffs((int)(svb.f_frsize >> 1));

	if (type == VFS_USED)
		return ((size_t)svb.f_blocks - (size_t)svb.f_bfree) << ffs((int)(svb.f_frsize >> 1));

	return (size_t)svb.f_blocks << ffs((int)(svb.f_frsize >> 1)); /* VFS_SIZE */
}

/* Create non-existent parents and a file or dir */
static bool xmktree(char *path, bool dir, bool tree)
{
	char *p = path;
	char *slash = path;

	if (!p || !*p)
		return FALSE;

	if (tree) {
		/* Skip the first '/' */
		++p;

		while (*p != '\0') {
			if (*p == '/') {
				slash = p;
				*p = '\0';
			} else {
				++p;
				continue;
			}

			/* Create folder from path to '\0' inserted at p */
			if (mkdir(path, 0777) == -1 && errno != EEXIST) {
#ifdef _HAIKU__
				// XDG_CONFIG_HOME contains a directory
				// that is read-only, but the full path
				// is writeable.
				// Try to continue and see what happens.
				// TODO: Find a more robust solution.
				if (errno == B_READ_ONLY_DEVICE)
					goto next;
#endif
				DPRINTF_S("mkdir1!");
				DPRINTF_S(path);
				DPRINTF_S(strerror(errno));
				*slash = '/';
				return FALSE;
			}

#ifdef _HAIKU__
next:
#endif
			/* Restore path */
			*slash = '/';
			++p;
		}
	}

	if (dir) {
		if (mkdir(path, 0777) == -1 && errno != EEXIST) {
			DPRINTF_S("mkdir2!");
			DPRINTF_S(path);
			DPRINTF_S(strerror(errno));
			return FALSE;
		}
	} else {
		int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, S_IWUSR | S_IRUSR); /* Forced create mode for files */

		if (fd == -1 && errno != EEXIST) {
			DPRINTF_S("open!");
			DPRINTF_S(strerror(errno));
			return FALSE;
		}

		close(fd);
	}

	return TRUE;
}

/* List or extract archive */
static bool handle_archive(char *fpath /* in-out param */, char op)
{
	char arg[] = "-tvf"; /* options for tar/bsdtar to list files */
	char *util, *outdir = NULL;
	bool x_to = FALSE;
	bool is_atool = (!g_state.usebsdtar && getutil(utils[UTIL_ATOOL]));

	if (op == 'x') {
		char *name = xstrdup(xbasename(fpath));
		if (!name) {
			printwarn(NULL);
			return FALSE;
		}
		char *suggest = strchr(name, '.');

		if (suggest && (suggest != name))
			*suggest = '\0';

		outdir = xreadline(is_atool ? "." : name, messages[MSG_NEW_PATH]);
		free(name);

		if (!outdir || !*outdir) {
			cancelled();
			return FALSE;
		}
		/* Do not create smart context for current dir */
		if (!(*outdir == '.' && outdir[1] == '\0')) {
			if (!xmktree(outdir, TRUE, TRUE) || (chdir(outdir) == -1)) {
				printwarn(NULL);
				return FALSE;
			}
			/* Copy the new dir path to open it in smart context */
			outdir = getcwd(NULL, 0); // NOLINT
			if (!outdir)
				return FALSE;
			x_to = TRUE;
		}
	}

	if (is_atool) {
		util = utils[UTIL_ATOOL];
		arg[1] = op;
		arg[2] = '\0';
	} else if (getutil(utils[UTIL_BSDTAR])) {
		util = utils[UTIL_BSDTAR];
		if (op == 'x')
			arg[1] = op;
	} else if (is_suffix(fpath, ".zip")) {
		util = utils[UTIL_UNZIP];
		arg[1] = (op == 'l') ? 'v' /* verbose listing */ : '\0';
		arg[2] = '\0';
	} else {
		util = utils[UTIL_TAR];
		if (op == 'x')
			arg[1] = op;
	}

	if (op == 'x') /* extract */
		spawn(util, arg, fpath, NULL, F_NORMAL | F_MULTI);
	else /* list */
		get_output(util, arg, fpath, -1, TRUE);

	if (x_to) {
		if (chdir(xdirname(fpath)) == -1) {
			printwarn(NULL);
			free(outdir);
			return FALSE;
		}
		xstrsncpy(fpath, outdir, PATH_MAX);
		free(outdir);
	} else if (op == 'x')
		fpath[0] = '\0';

	return TRUE;
}

static char *visit_parent(char *path, char *newpath, int *presel)
{
	char *dir;

	/* There is no going back */
	if (istopdir(path)) {
		/* Continue in type-to-nav mode, if enabled */
		if (cfg.filtermode && presel)
			*presel = FILTER;
		return NULL;
	}

	/* Use a copy as xdirname() may change the string passed */
	if (newpath)
		xstrsncpy(newpath, path, PATH_MAX);
	else
		newpath = path;

	dir = xdirname(newpath);
	if (chdir(dir) == -1) {
		printwarn(presel);
		return NULL;
	}

	return dir;
}

static void valid_parent(char *path, char *lastname)
{
	/* Save history */
	xstrsncpy(lastname, xbasename(path), NAME_MAX + 1);

	while (!istopdir(path))
		if (visit_parent(path, NULL, NULL))
			break;

	printwarn(NULL);
	xdelay(XDELAY_INTERVAL_MS);
}

static bool archive_mount(char *newpath)
{
	char *dir, *cmd = xgetenv("NNN_ARCHMNT", utils[UTIL_ARCHMNT]);
	char *name = pdents[cur].name;
	size_t len = pdents[cur].nlen;
	char mntpath[PATH_MAX];

	if (!getutil(cmd)) {
		printmsg("install utility (archivemount)");
		return FALSE;
	}

	dir = xstrdup(name);
	if (!dir) {
		printmsg(messages[MSG_FAILED]);
		return FALSE;
	}

	while (len > 1)
		if (dir[--len] == '.') {
			dir[len] = '\0';
			break;
		}

	DPRINTF_S(dir);

	/* Create the mount point */
	mkpath(cfgpath, toks[TOK_MNT], mntpath);
	mkpath(mntpath, dir, newpath);
	free(dir);

	if (!xmktree(newpath, TRUE, TRUE)) {
		printwarn(NULL);
		return FALSE;
	}

	/* Mount archive */
	DPRINTF_S(name);
	DPRINTF_S(newpath);
	if (spawn(cmd, name, newpath, NULL, F_NORMAL)) {
		printmsg(messages[MSG_FAILED]);
		return FALSE;
	}

	return TRUE;
}

static bool remote_mount(char *newpath)
{
	uchar_t flag = F_CLI;
	int opt;
	char *tmp, *env;
	bool r = getutil(utils[UTIL_RCLONE]), s = getutil(utils[UTIL_SSHFS]);
	char mntpath[PATH_MAX];

	if (!(r || s)) {
		printmsg("install sshfs/rclone");
		return FALSE;
	}

	if (r && s)
		opt = get_input_in(messages[MSG_REMOTE_OPTS], "sr");
	else
		opt = (!s) ? 'r' : 's';

	if (opt == 's')
		env = xgetenv("NNN_SSHFS", utils[UTIL_SSHFS]);
	else if (opt == 'r') {
		flag |= F_NOWAIT | F_NOTRACE;
		env = xgetenv("NNN_RCLONE", "rclone mount");
	} else { /* Esc */
		cancelled();
		return FALSE;
	}

	tmp = xreadline(NULL, "Host[:dir] > ");
	if (!tmp[0]) {
		cancelled();
		return FALSE;
	}

	char *div = strchr(tmp, ':');

	if (div)
		*div = '\0';

	/* Create the mount point */
	mkpath(cfgpath, toks[TOK_MNT], mntpath);
	mkpath(mntpath, tmp, newpath);
	if (!xmktree(newpath, TRUE, TRUE)) {
		printwarn(NULL);
		return FALSE;
	}

	if (!div) { /* Convert "host" to "host:" */
		size_t len = xstrlen(tmp);

		tmp[len] = ':';
		tmp[len + 1] = '\0';
	} else
		*div = ':';

	/* Connect to remote */
	if (opt == 's') {
		if (spawn(env, tmp, newpath, NULL, flag)) {
			printmsg(messages[MSG_FAILED]);
			return FALSE;
		}
	} else {
		spawn(env, tmp, newpath, NULL, flag);
		printmsg(messages[MSG_RCLONE_DELAY]);
		xdelay(XDELAY_INTERVAL_MS << 2); /* Set 4 times the usual delay */
	}

	return TRUE;
}

/*
 * Unmounts if the directory represented by name is a mount point.
 * Otherwise, asks for hostname
 * Returns TRUE if directory needs to be refreshed *.
 */
static bool unmount(char *name, char *newpath, int *presel, char *currentpath)
{
#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__DragonFly__)
	static char cmd[] = "umount";
#else
	static char cmd[] = "fusermount3"; /* Arch Linux utility */
	static bool found = FALSE;
#endif
	char *tmp = name;
	struct stat sb, psb = {0};
	bool child = FALSE;
	bool parent = FALSE;
	bool hovered = FALSE;
	char mntpath[PATH_MAX];

#if !defined(__APPLE__) && !defined(__FreeBSD__) && !defined(__DragonFly__)
	/* On Ubuntu it's fusermount */
	if (!found && !getutil(cmd)) {
		cmd[10] = '\0';
		found = TRUE;
	}
#endif

	mkpath(cfgpath, toks[TOK_MNT], mntpath);

	if (tmp && strcmp(mntpath, currentpath) == 0) {
		mkpath(mntpath, tmp, newpath);
		child = lstat(newpath, &sb) != -1;
		parent = lstat(xdirname(newpath), &psb) != -1;
		if (!child && !parent) {
			*presel = MSGWAIT;
			return FALSE;
		}
	}

	if (!tmp || !child || !S_ISDIR(sb.st_mode) || (child && parent && sb.st_dev == psb.st_dev)) {
		tmp = xreadline(NULL, messages[MSG_HOSTNAME]);
		if (!tmp[0])
			return FALSE;
		if (name && (tmp[0] == '-') && (tmp[1] == '\0')) {
			mkpath(currentpath, name, newpath);
			hovered = TRUE;
		}
	}

	if (!hovered)
		mkpath(mntpath, tmp, newpath);

	if (!xdiraccess(newpath)) {
		*presel = MSGWAIT;
		return FALSE;
	}

#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__DragonFly__)
	if (spawn(cmd, newpath, NULL, NULL, F_NORMAL)) {
#else
	if (spawn(cmd, "-qu", newpath, NULL, F_NORMAL)) {
#endif
		if (get_yn(messages[MSG_LAZY]) != 'y')
			return FALSE;

#ifdef __APPLE__
		if (spawn(cmd, "-l", newpath, NULL, F_NORMAL)) {
#elif defined(__FreeBSD__) || defined(__DragonFly__)
		if (spawn(cmd, "-f", newpath, NULL, F_NORMAL)) {
#else
		if (spawn(cmd, "-quz", newpath, NULL, F_NORMAL)) {
#endif
			printwait(messages[MSG_FAILED], presel);
			return FALSE;
		}
	}

	if (rmdir(newpath) == -1) {
		printwarn(presel);
		return FALSE;
	}

	return TRUE;
}

static void lock_terminal(void)
{
	spawn(xgetenv("NNN_LOCKER", utils[UTIL_LOCKER]), NULL, NULL, NULL, F_CLI);
}

static void printkv(kv *kvarr, FILE *f, uchar_t max, uchar_t id)
{
	char *val = (id == NNN_BMS) ? bmstr : pluginstr;

	for (uchar_t i = 0; i < max && kvarr[i].key; ++i)
		fprintf(f, " %c: %s\n", (char)kvarr[i].key, val + kvarr[i].off);
}

/* The command of a background (!& or -!&) plugin, else NULL */
static const char *plugcmd(const char *name)
{
	name += (*name == '-');
	if (strncmp(name, "!&", 2) != 0)
		return NULL;
	for (name += 2; ISBLANK(*name); ++name)
		;
	return name;
}

/* Reads the first "# Description:" line of a plugin script, "" if there is none */
static void plugdesc(const char *name, char *desc, size_t size)
{
	char file[PATH_MAX], line[256];
	FILE *f;

	desc[0] = '\0';
	if (*name == '-') /* The no-refresh flag is not part of the name */
		++name;
	if (*name == '!') { /* A command: a background one is described by its trailing comment */
		const char *cmd = plugcmd(name), *note = cmd ? strstr(cmd, " # ") : NULL;

		if (note)
			snprintf(desc, size, "%s", note + 3);
		return;
	}

	mkpath(plgpath, name, file);
	f = fopen(file, "r");
	if (!f)
		return;

	while (fgets(line, sizeof(line), f))
		if (!strncmp(line, "# Description:", 14)) {
			const char *p = line + 14;

			while (ISBLANK(*p))
				++p;
			snprintf(desc, size, "%.*s", (int)strcspn(p, "\r\n"), p);
			break;
		}

	fclose(f);
}

/* An executable script, relative to the plugins folder, that no key runs */
static bool is_unbound_script(const char *rel)
{
	char file[PATH_MAX];
	struct stat sb;

	for (uchar_t i = 0; i < maxplug && plug && plug[i].key; ++i) {
		const char *bound = pluginstr + plug[i].off;

		if (!xstrcmp(bound + (*bound == '-'), rel))
			return FALSE;
	}

	mkpath(plgpath, rel, file);
	return !stat(file, &sb) && S_ISREG(sb.st_mode) && !access(file, X_OK);
}

/* Adds rel to the list if it is a plugin no key runs */
static void add_unbound(char ***list, int *n, const char *rel)
{
	char **grown;

	if (!is_unbound_script(rel))
		return;

	grown = realloc(*list, (*n + 1) * sizeof(**list));
	if (!grown)
		return;

	*list = grown;
	grown[*n] = strdup(rel);
	if (grown[*n])
		++*n;
}

/* Lists, sorted, the plugins no key runs: in the plugins folder and in its non-hidden sub-folders */
static int unbound_plugins(char ***list)
{
	DIR *dir = opendir(plgpath), *subdir;
	struct dirent *dp, *sp;
	int n = 0;

	*list = NULL;
	if (!dir)
		return 0;

	while ((dp = readdir(dir))) {
		char sub[PATH_MAX], rel[PATH_MAX];

		if (dp->d_name[0] == '.')
			continue;

		mkpath(plgpath, dp->d_name, sub);
		subdir = opendir(sub);
		if (!subdir) {
			add_unbound(list, &n, dp->d_name);
			continue;
		}

		while ((sp = readdir(subdir))) {
			if (sp->d_name[0] == '.')
				continue;

			snprintf(rel, sizeof(rel), "%s/%s", dp->d_name, sp->d_name);
			add_unbound(list, &n, rel);
		}
		closedir(subdir);
	}

	closedir(dir);
	if (n)
		qsort(*list, n, sizeof(**list), namecmp);
	return n;
}

/* A plugin's name in the popup: without its sub-folder (a command keeps its text) */
static const char *plugshown(const char *name)
{
	const char *cmd = plugcmd(name);

	if (cmd) { /* A background command shows as the name of what it runs */
		static char shown[NAME_MAX + 1];

		snprintf(shown, sizeof(shown), "%.*s", (int)strcspn(cmd, " \t"), cmd);
		return xbasename(shown);
	}

	const char *base = strrchr(name, '/');

	return (!base || *name == '!' || (*name == '-' && name[1] == '!')) ? name : base + 1;
}

/* One row of the plugin popup; a name without a description is not padded */
static void plug_row(FILE *f, const char *key, int width, const char *name, const char *desc)
{
	fprintf(f, " %-3s  %-*s  %s\n", key, *desc ? width : 0, name, desc);
}

/*
 * Lists the plugins in a floating window; returns the key pressed, or that of the row
 * chosen with Enter. For a row without a key, returns '\r' with the plugin in picked;
 * Ctrl+F returns with the highlighted plugin's file, if any, in picked.
 */
static int pick_plugkey(char *picked)
{
	enum { PLUG_ROW = 2 }; /* The first plugin row, after the header and ? */
	int keyed = 0;
	char *buf = NULL;
	size_t len = 0;
	FILE *f = open_memstream(&buf, &len);

	picked[0] = '\0';
	if (!f)
		return ESC;

	char **names = NULL; /* The plugins without a key */
	int n = unbound_plugins(&names), width = sizeof("PLUGIN") - 1;

	for (int i = 0; i < n; ++i)
		width = MAX(width, (int)xstrlen(plugshown(names[i])));
	for (uchar_t i = 0; i < maxplug && plug[i].key; ++i)
		width = MAX(width, (int)xstrlen(plugshown(pluginstr + plug[i].off)));

	plug_row(f, "KEY", width, "PLUGIN", "DESCRIPTION");
	plug_row(f, "?", width, "", "Available plugins (online catalog)");

	for (uchar_t i = 0; i < maxplug && plug[i].key; ++i, ++keyed) {
		const char *name = pluginstr + plug[i].off, key[] = {(char)plug[i].key, '\0'};
		char desc[128];

		plugdesc(name, desc, sizeof(desc));
		plug_row(f, key, width, plugshown(name), desc);
	}
	for (int i = 0; i < n; ++i) {
		char desc[128];

		plugdesc(names[i], desc, sizeof(desc));
		plug_row(f, "", width, plugshown(names[i]), desc);
	}
	fclose(f);

	fw_key = ESC;
	if (len) {
		fw_title = "Select Plugin";
		fw_pick = TRUE;
		fw_sel = PLUG_ROW;
		show_content_in_floating_window(buf, len, NULL, FALSE);
		fw_pick = FALSE;
		fw_title = NULL;
	}
	free(buf);

	int key = fw_key;

	if (key == '\r' || key == CONTROL('F')) {
		int row = fw_sel - PLUG_ROW;
		const char *name = NULL; /* The highlighted plugin's file, if it is one */

		if (row >= keyed)
			name = (row - keyed < n) ? names[row - keyed] : NULL;
		else if (row >= 0) {
			name = pluginstr + plug[row].off;
			name += (*name == '-'); /* The no-refresh flag is not part of the name */
			if (*name == '!') /* A command, not a file */
				name = NULL;
		}

		if (name)
			xstrsncpy(picked, name, PATH_MAX);

		if (key == '\r') {
			if (row < 0)
				key = '?';
			else if (row < keyed)
				key = (uchar_t)plug[row].key;
			else if (!name)
				key = ESC;
		}
	}

	for (int i = 0; i < n; ++i)
		free(names[i]);
	free(names);
	return key;
}

/* By key, a before A before b; a repeated key keeps its order, as the first one wins */
static int plugcmp(const void *va, const void *vb)
{
	const kv *a = va, *b = vb;
	int d = ((tolower(a->key) << 1) + !!isupper(a->key)) - ((tolower(b->key) << 1) + !!isupper(b->key));

	return d ? d : (int)a->off - (int)b->off;
}

static bool lazy_parse_plug(void)
{
	if (!g_state.plugparsed) {
		g_state.plugparsed = 1;
		if (!parsekvpair(&plug, &pluginstr, NNN_PLUG, &maxplug)) {
			printwait(env_cfg[NNN_PLUG], NULL);
			return FALSE;
		}
		if (plug)
			qsort(plug, maxplug, sizeof(*plug), plugcmp);
	}
	return TRUE;
}

static void printkeys(kv *kvarr, char *buf, uchar_t max)
{
	uchar_t i = 0;

	for (; i < max && kvarr[i].key; ++i) {
		buf[i << 1] = ' ';
		buf[(i << 1) + 1] = kvarr[i].key; // NOLINT
	}

	buf[i << 1] = '\0';
}

/* Show keys and get user's preferred key as input, uses g_buf */
static int get_kv_input(kv *kvarr, char *pref, uchar_t max)
{
	int r = snprintf(g_buf, CMD_LEN_MAX, "%s%s", messages[MSG_KEYS], pref);

	printkeys(kvarr, g_buf + r, max);
	return get_input(g_buf);
}

static size_t handle_bookmark(const char *bmark, char *newpath)
{
	int key = '\r';
	size_t r;

	if (maxbm || bmark)
		key = get_kv_input(bookmark, bmark ? " ," : "", maxbm);

	r = FALSE;
	if (key == ',') /* Visit marked directory */
		bmark ? xstrsncpy(newpath, bmark, PATH_MAX) : (r = MSG_NOT_SET);
	else if (key == '\r') { /* Visit bookmarks directory */
		mkpath(cfgpath, toks[TOK_BM], newpath);
		g_state.selbm = 1;
	} else if (key == ESC)
		return MSG_SILENT; /* Back to the main screen, no message */
	else if (!get_kv_val(bookmark, newpath, key, maxbm, NNN_BMS))
		r = MSG_INVALID_KEY;

	if (!r && chdir(newpath) == -1) {
		r = MSG_ACCESS;
		if (g_state.selbm)
			g_state.selbm = 0;
	}

	return r;
}

/*
 * Ask for the archive name. A name that resolves to a file the archive is made from (the hovered
 * one, or any selected one) would replace it, so the prompt stays with the typed name until it is
 * changed or cancelled with Esc.
 */
static char *ask_archive_name(const char *prefill, bool hovered, const char *path, char *newpath)
{
	char typed[PATH_MAX], full[PATH_MAX];
	const char *prompt = messages[MSG_ARCHIVE_NAME];
	char *name, *abs;

	for (;;) {
		name = xreadline(prefill, prompt);
		if (!name || !*name || !(abs = abspath(name, NULL, newpath)))
			return name;

		if (hovered)
			mkpath(path, pdents[cur].name, full);
		if (!(hovered ? xstrcmp(abs, full) == 0 : sel_has_path(abs)))
			return name;

		xstrsncpy(typed, name, sizeof(typed));
		prefill = typed;
		prompt = "Save archive as (pick another name): ";
	}
}

static void add_bookmark(char *path, char *newpath, int *presel)
{
	char *dir = xbasename(path);

	dir = xreadline(dir[0] ? dir : NULL, messages[MSG_BM_NAME]);
	if (dir && *dir) {
		size_t r = mkpath(cfgpath, toks[TOK_BM], newpath);

		newpath[r - 1] = '/';
		xstrsncpy(newpath + r, dir, PATH_MAX - r);
		printwait((symlink(path, newpath) == -1) ? strerror(errno) : newpath, presel);
	} else
		cancelled();
}

/*
 * The help string tokens (each line) start with a HEX value which indicates
 * the number of spaces to print before the particular token. In the middle,
 * %NN can be used to insert a run of spaces, e.g %10 will print 10 spaces.
 * %NN MUST be 2 characters long, e.g %05 for 5 spaces.
 *
 * This method was chosen instead of a flat string because the number of bytes
 * in help was increasing the binary size by around a hundred bytes. This would
 * only have increased as we keep adding new options.
 */
/* The arrow for the direction word at p in a help key, else NULL */
static const char *help_arrow(const char *p)
{
	static const char * const arrows[][2] = {
		{"Up", "\u2191"}, {"Dn", "\u2193"}, {"Lt", "\u2190"}, {"Rt", "\u2192"},
	};

	for (size_t i = 0; i < ELEMENTS(arrows); ++i)
		if (!strncmp(p, arrows[i][0], 2) && p[2] == ' ')
			return arrows[i][1];

	return NULL;
}

static void show_help(const char *path)
{
	static const char helpstr[] = {
	"1NAVIGATION\n"
	"9Up k  Prev%14PgUp ^U  Page up\n"
	"9Dn j  Next%14PgDn ^D  Page down\n"
	"9Lt h  Parent%14~ ` ^  HOME, /, git root\n"
	"5Ret Rt l  Open%18@ -  Start dir, last dir\n"
	"0%15Archive: l o x m\n"
	"9g ^A  Top%21'  First file/match\n"
	"9G ^E  End%21J  Jump to entry/offset\n"
	"9b ^/  Select bookmark%05B (,)  Book(mark)\n"
	"b^y  Next young%13^J  Toggle auto-advance on open\n"
	"c:  Go to a typed path\n"
	"0\n"
	"1CONTEXTS & QUIT\n"
	"a1-8  Context%11(Sh)Tab  Cycle/new context\n"
	"4q Alt+Esc  Quit context%12R  Reopen context\n"
	"7Esc ^Q  Quit%20Q  Pick/err, quit\n"
	"b^G  QuitCD\n"
	"0\n"
	"1FILTER & PROMPT\n"
	"c/  Filter (/: see below)%02^N  Toggle type-to-nav\n"
	"b^K  Find below\n"
	"a/ :  Toggle mode, toggle case\n"
	"aEsc  Exit prompt%12^L  Clear/apply filter\n"
	"0\n"
	"1DISPLAY\n"
	"cd  Detail mode toggle%06.  Toggle hidden\n"
	"ci  Toggle git status%07M  Toggle permissions\n"
	"cy  Cycle time format%07I  Cycle sizes\n"
	"cY  Toggle time of day%06F  Cycle files/folders\n"
	"cH  Toggle status line%06P  Preview toggle\n"
	"9t ^T  Sort toggles%12T  Set time type\n"
	"4S-Dn S-Up  Scroll thumbnails\n"
	"b^L  Redraw\n"
	"0\n"
	"1FILES\n"
	"9o ^O  Open with%15n  New/link (^g pastes)\n"
	"9f ^F  File stats%14e  Edit file\n"
	"b^R  Rename/dup%14r  Batch rename\n"
	"cz  Archive%17>  Export list\n"
	"c*  Toggle exe%12m-m  Select range/clear\n"
	"6Space +  (Un)select%14A  Invert sel\n"
	"ca  Select all%11w ^W  Cp/mv sel as\n"
	"9p ^P  Copy here%15E  Edit sel list\n"
	"9v ^V  Move here%15S  Listed sel size\n"
	"9x ^X  Delete or trash%07Esc  Send to FIFO\n"
	"cX  Delete (rm -rf)%09D  Dir disk usage\n"
	"cC  Copy name%14^B  Copy path\n"
	"0\n"
	"1MISC\n"
	"4; Alt+key  Run plugin\n"
	"9! ^]  Shell%19]  Cmd prompt\n"
	"c=  Launch app%14s  Manage session\n"
	"cc  Connect remote%10u  Unmount remote/archive\n"
	"c0  Lock%20?  Help, conf\n"
	};

	int fd = create_tmp_file();
	if (fd == -1)
		return;
	FILE *f = fdopen(fd, "wb");
	if (f == NULL) {
		close(fd);
		unlink(g_tmpfpath);
		return;
	}

	char *prog = xgetenv(env_cfg[NNN_HELP], NULL);
	if (prog)
		get_output(prog, NULL, NULL, fd, FALSE);

	/* Only less is known to render bold and underline; other pagers get plain text */
	const char *pbase = strrchr(pager, '/');
	bool isless = !strcmp(pbase ? pbase + 1 : pager, "less");
	const char *bold = isless ? "\033[1m" : "", *head = isless ? "\033[1;4m" : "";
	const char *sgr0 = isless ? "\033[0m" : "";
	bool utf8 = !strcmp(nl_langinfo(CODESET), "UTF-8");

	bool hex = true, cell = false; /* cell: at the start of a "key  action" column */
	const char *end = helpstr + sizeof(helpstr) - 1, *key = NULL, *keyend = NULL;

	for (const char *s = helpstr; s < end; ++s) {
		if (hex) {
			for (int k = 0, n = xchartohex(*s); k < n; ++k)
				fputc(' ', f);

			/* Section headings are the lines in capitals */
			const char *p = s + 1;

			while (isupper((uchar_t)*p) || *p == ' ' || *p == '&')
				++p;
			if (p > s + 1 && *p == '\n') {
				fprintf(f, "%s%.*s%s", head, (int)(p - s - 1), s + 1, sgr0);
				s = p - 1;
				hex = false;
				continue;
			}
			cell = true;
		} else if (*s == '%') {
			int n = ((s[1] - '0') * 10) + (s[2] - '0');
			for (int k = 0; k < n; ++k)
				fputc(' ', f);
			s += 2;
			cell = true;
		} else {
			if (cell) { /* The key is the text up to two spaces */
				cell = false;
				keyend = strstr(s, "  ");
				if (keyend && memchr(s, '%', keyend - s) == NULL && memchr(s, '\n', keyend - s) == NULL) {
					key = s;
					/* An arrow is a column narrower than its word: pad to stay aligned */
					for (const char *p = s; utf8 && p < keyend; ++p)
						if ((p == s || p[-1] == ' ') && help_arrow(p))
							fputc(' ', f);
					fputs(bold, f);
				} else
					key = keyend = NULL;
			}
			if (s == keyend)
				fputs(sgr0, f);

			const char *arrow = (utf8 && keyend && s < keyend && (s == key || s[-1] == ' '))
					    ? help_arrow(s) : NULL;

			if (arrow) {
				fputs(arrow, f);
				++s; /* The words are two letters */
			} else
				fputc(*s, f);
		}
		hex = (*s == '\n');
	}

#ifndef NOSSN
	if (curssn[0])
		fprintf(f, "\nSESSION: %s\n", curssn);
#endif

	fprintf(f, "\n%sCONTEXTS%s\n", head, sgr0);
	for (uchar_t i = 0; i < CTX_MAX; ++i)
		if (g_ctx[i].c_cfg.ctxactive)
			fprintf(f, " %u%c %s\n", i + 1, (cfg.curctx == i) ? '*' : ' ', g_ctx[i].c_path);

	fprintf(f, "\nVOLUME: avail:%s ", coolsize(get_fs_info(path, VFS_AVAIL)));
	fprintf(f, "used:%s ", coolsize(get_fs_info(path, VFS_USED)));
	fprintf(f, "size:%s\n\n", coolsize(get_fs_info(path, VFS_SIZE)));

#ifdef PCRE2
	fprintf(f, "REGEX FILTER: PCRE2\n\n");
#else
	fprintf(f, "REGEX FILTER: POSIX extended (no lookahead)\n\n");
#endif

	if (bookmark || mark) {
		fprintf(f, "%sBOOKMARKS%s\n", head, sgr0);
		printkv(bookmark, f, maxbm, NNN_BMS);
		if (mark)
			fprintf(f, " ,: %s\n", mark);
		fprintf(f, "\n");
	}

	lazy_parse_plug();
	if (plug) {
		fprintf(f, "%sPLUGIN KEYS%s\n", head, sgr0);
		printkv(plug, f, maxplug, NNN_PLUG);
		fprintf(f, "\n");
	}

	for (uchar_t i = NNN_OPENER; i <= NNN_TRASH; ++i) {
		char *s = getenv(env_cfg[i]);
		if (s)
			fprintf(f, "%s: %s\n", env_cfg[i], s);
	}

	if (selpath)
		fprintf(f, "SELECTION FILE: %s\n", selpath);

	fprintf(f, "\nv%s\n", VERSION);
	fclose(f); // also closes fd

	/* less would show the temp file path in its prompt; give it a plain one instead */
	if (isless)
		spawn(pager, "-R", "-PHelp\\: lines %lt-%lb of %L ?e(end):(more below). [/] Search [q] Close",
		      g_tmpfpath, F_CLI | F_TTY);
	else
		spawn(pager, g_tmpfpath, NULL, NULL, F_CLI | F_TTY);
	unlink(g_tmpfpath);
}

static void setexports(const char *path)
{
	char dvar[] = "d0";
	char fvar[] = "f0";

	if (ndents) {
		setenv(envs[ENV_NCUR], pdents[cur].name, 1);
		xstrsncpy(g_ctx[cfg.curctx].c_name, pdents[cur].name, NAME_MAX + 1);
	} else if (g_ctx[cfg.curctx].c_name[0])
		g_ctx[cfg.curctx].c_name[0] = '\0';

	for (uchar_t i = 0; i < CTX_MAX; ++i) {
		if (g_ctx[i].c_cfg.ctxactive) {
			dvar[1] = fvar[1] = '1' + i;
			setenv(dvar, g_ctx[i].c_path, 1);

			if (g_ctx[i].c_name[0]) {
				mkpath(g_ctx[i].c_path, g_ctx[i].c_name, g_buf);
				setenv(fvar, g_buf, 1);
			}
		}
	}
	setenv("NNN_INCLUDE_HIDDEN", xitoa(cfg.showhidden), 1);
	setenv("NNN_PREFER_SELECTION", xitoa(cfg.prefersel), 1);
	setenv("NNN_LISTCOLS", xitoa(list_width(curscroll, MIN(ONSCREEN + curscroll, ndents))), 1);
	setenv("NNN_COLS", xitoa(xcols), 1);
	setenv("PWD", path, 1);
}

static void run_cmd_as_plugin(const char *file, ushort_t flags, enum action *action)
{
	size_t len;

	xstrsncpy(g_buf, file, PATH_MAX);

	len = xstrlen(g_buf);

	if (len > 1 && g_buf[len - 1] == '*') {
		flags &= ~F_CONFIRM; /* Skip user confirmation */
		g_buf[len - 1] = '\0'; /* Get rid of trailing no confirmation symbol */
		--len;
	}

	if (flags & F_PAGE)
		get_output(utils[UTIL_SH_EXEC], g_buf, NULL, -1, TRUE);
	else if (flags & F_WINDOW) {
		char *content = NULL;
		size_t content_len = 0;
		char * const cmds[] = { utils[UTIL_SH_EXEC], };

		if (buffer_command_output(cmds, g_buf, NULL, ELEMENTS(cmds), &content, &content_len))
			show_content_in_floating_window(content, content_len, action, strstr(g_buf, "$nnn") != NULL);
		free(content);
	} else
		spawn(utils[UTIL_SH_EXEC], g_buf, NULL, NULL, flags);
}

static bool plctrl_init(void)
{
	size_t len;

	/* g_tmpfpath is used to generate tmp file names */
	g_tmpfpath[tmpfplen - 1] = '\0';
	len = xstrsncpy(g_pipepath, g_tmpfpath, TMP_LEN_MAX);
	g_pipepath[len - 1] = '/';
	len = xstrsncpy(g_pipepath + len, "nnn-pipe.", TMP_LEN_MAX - len) + len;
	xstrsncpy(g_pipepath + len - 1, xitoa(getpid()), TMP_LEN_MAX - len);
	setenv(env_cfg[NNN_PIPE], g_pipepath, TRUE);

	return EXIT_SUCCESS;
}

static void rmlistpath(void)
{
	if (listpath) {
		DPRINTF_S(__func__);
		DPRINTF_S(listpath);
		spawn(utils[UTIL_RM_RF], listpath, NULL, NULL, F_NOTRACE | F_MULTI);
		/* Do not free if program was started in list mode */
		if (listpath != initpath)
			free(listpath);
		listpath = NULL;
	}
}

static ssize_t read_nointr(int fd, void *buf, size_t count)
{
	ssize_t len;

	do
		len = read(fd, buf, count);
	while (len == -1 && errno == EINTR);

	return len;
}

static char *readpipe(int fd, char *ctxnum, char **path, char *openfile)
{
	char ctx, *nextpath = NULL;

	if (read_nointr(fd, g_buf, 1) != 1)
		return NULL;

	if (g_buf[0] == '-') { /* Clear selection on '-' */
		clearselection();
		if (read_nointr(fd, g_buf, 1) != 1)
			return NULL;
	}

	if (g_buf[0] == '+')
		ctx = get_free_ctx() + 1;
	else if (g_buf[0] < '0')
		return NULL;
	else {
		ctx = g_buf[0] - '0';
		if (ctx > CTX_MAX)
			return NULL;
	}

	if (read_nointr(fd, g_buf, 1) != 1)
		return NULL;

	char op = g_buf[0];

	if (op == 'c' || op == 'o') {
		ssize_t len = read_nointr(fd, g_buf, PATH_MAX);

		if (len <= 0)
			return NULL;

		g_buf[len] = '\0'; /* Terminate the path read */

		if (op == 'o' && g_buf[0] == '/') {
			char *base = xbasename(g_buf);

			if (!*base)
				return NULL;
			xstrsncpy(openfile, base, NAME_MAX + 1);
			nextpath = xdirname(g_buf);
		} else if (op == 'c' && g_buf[0] == '/') {
			nextpath = g_buf;
			len = xstrlen(g_buf);
			while (--len && (g_buf[len] == '/')) /* Trim all trailing '/' */
				g_buf[len] = '\0';
		}
	} else if (op == 'l') {
		rmlistpath(); /* Remove last list mode path, if any */
		nextpath = load_input(fd, *path);
	} else if (op == 'p') {
		free(selpath);
		selpath = NULL;
		clearselection();
		g_state.picker = 0;
		g_state.picked = 1;
	}

	*ctxnum = ctx;

	return nextpath;
}

/*
 * path: current directory path, updated if the plugin changes context
 * file: plugin name or command to execute
 * runfile: file name passed to the plugin
 * openfile: file name requested by the plugin's 'o' pipe opcode
 * lastname, lastdir: current context state, updated on context change
 * action: optional action requested by a command plugin
 */
static bool run_plugin(char **path, const char *file, char *runfile, char *openfile,
		       char **lastname, char **lastdir, enum action *action)
{
	pid_t p;
	char ctx = 0;
	ushort_t flags = 0;
	bool cmd_as_plugin = FALSE;
	char *nextpath;

	if (!g_state.pluginit) {
		plctrl_init();
		g_state.pluginit = 1;
	}

	setexports(*path);

	/* Check for run-cmd-as-plugin mode */
	if (*file == '!') {
		flags = F_MULTI | F_CONFIRM;
		++file;

		if (*file == '|') { /* Check if output should be paged */
			flags |= F_PAGE;
			++file;
		} else if (*file == '>') { /* Check if floating window should be used */
			flags |= F_WINDOW;
			++file;
			//*action = SEL_REDRAW;
		} else if (*file == '&') { /* Check if GUI flags are to be used */
			flags = F_MULTI | F_NOTRACE | F_NOWAIT;
			++file;
		}

		if (!*file)
			return FALSE;

		if ((flags & F_NOTRACE) || (flags & F_PAGE) || (flags & F_WINDOW)) {
			run_cmd_as_plugin(file, flags, action);
			return TRUE;
		}

		cmd_as_plugin = TRUE;
	}

	if (mkfifo(g_pipepath, 0600) != 0) {
		return FALSE;
	}

	exitcurses();

	p = fork();

	if (!p) { // In child
		int wfd = open(g_pipepath, O_WRONLY | O_CLOEXEC);

		if (wfd == -1)
			_exit(EXIT_FAILURE);
		/* Restore sigpipe handler to default */
		sigaction(SIGPIPE, &(struct sigaction){.sa_handler = SIG_DFL}, NULL);

		if (!cmd_as_plugin) {
			char *sel = NULL;
			char std[2] = "-";

			/* Generate absolute path to plugin */
			mkpath(plgpath, file, g_buf);

			if (g_state.picker)
				sel = selpath ? selpath : std;

			if (runfile && runfile[0]) {
				xstrsncpy(*lastname, runfile, NAME_MAX);
				spawn(g_buf, *lastname, *path, sel, 0);
			} else
				spawn(g_buf, NULL, *path, sel, 0);
		} else
			run_cmd_as_plugin(file, flags, NULL);

		close(wfd);
		_exit(EXIT_SUCCESS);
	}

	int rfd;

	do
		rfd = open(g_pipepath, O_RDONLY);
	while (rfd == -1 && errno == EINTR);

	openfile[0] = '\0';
	nextpath = readpipe(rfd, &ctx, path, openfile);
	if (nextpath) {
		set_smart_ctx(ctx, nextpath, path, openfile[0] ? openfile : runfile,
			      lastname, lastdir);
		if (openfile[0])
			xstrsncpy(*lastname, openfile, NAME_MAX + 1);
	}

	close(rfd);

	if (openfile[0])
		ungetch('\r');

	/* wait for the child to finish. no zombies allowed */
	waitpid(p, NULL, 0);
	refresh();

	unlink(g_pipepath);

	return TRUE;
}

static bool launch_app(char *newpath)
{
	int r = F_NORMAL;
	char *tmp = newpath;

	mkpath(plgpath, utils[UTIL_LAUNCH], newpath);

	if (!getutil(utils[UTIL_FZF]) || access(newpath, X_OK) < 0) {
		tmp = xreadline(NULL, messages[MSG_APP_NAME]);
		r = F_NOWAIT | F_NOTRACE | F_MULTI;
	}

	if (tmp && *tmp) // NOLINT
		spawn(tmp, (r == F_NORMAL) ? "0" : NULL, NULL, NULL, r);

	return FALSE;
}

/* Returns TRUE if at least one command was run */
static bool prompt_run(void)
{
	bool ret = FALSE;
	char *cmdline, *next;
	int cnt_j, cnt_J, cmd_ret;
	size_t len;

	/* Run the command once per selected file */
	const char *xargs_j = "xargs -0 -I{} %s < '%s'";
	/* Append all selected files as arguments at once to the command */
	const char *xargs_J = "xargs -0 %s < '%s'";
	char cmd[CMD_LEN_MAX + 32]; // 32 for xargs format strings
#ifndef NORL
	char rlprompt[sizeof shprompt + 1];

	snprintf(rlprompt, sizeof rlprompt, "\n%s", shprompt);
#endif


	read_zsh_history();

	while (1) {
		selcmdpos = INVALID_POS;
#ifndef NORL
		if (g_state.picker || g_state.xprompt) {
#endif
			cmdline = xreadline(NULL, shprompt);
#ifndef NORL
		} else
			cmdline = getreadline(rlprompt);
#endif
		// Check for an empty command
		if (!cmdline || !cmdline[0])
			break;

		addcmdtohist(cmdline);
		ret = TRUE;
		len = xstrlen(cmdline);

		cnt_j = 0;
		next = cmdline;
		while ((next = strstr(next, "%j"))) {
			++cnt_j;

			// replace %j with {} for xargs later
			next[0] = '{';
			next[1] = '}';

			++next;
		}

		cnt_J = 0;
		next = cmdline;
		while ((next = strstr(next, "%J"))) {
			++cnt_J;

			// %J should be the last thing in the command
			if (next == cmdline + len - 2) {
				cmdline[len - 2] = '\0';
			}

			++next;
		}

		// We can't handle both %j and %J in a single command
		if (cnt_j && cnt_J)
			break;

		if (cnt_j)
			snprintf(cmd, CMD_LEN_MAX + 32, xargs_j, cmdline, selpath);
		else if (cnt_J)
			snprintf(cmd, CMD_LEN_MAX + 32, xargs_J, cmdline, selpath);

		cmd_ret = spawn(shell, "-c", (cnt_j || cnt_J) ? cmd : cmdline, NULL, F_CLI | F_CONFIRM);
		if ((cnt_j || cnt_J) && cmd_ret == 0)
			clearselection();
	}

	return ret;
}

/*
 * Prompt for a folder into newpath: pasted quotes and backslashes are removed and a file gives
 * the folder holding it. NULL if nothing was typed, or the path is too long.
 */
static char *read_cdpath(char *path, char *newpath)
{
	char *p = xreadline(NULL, "cd: "), *dst, *full;
	struct stat sb;

	while (*p == ' ')
		++p;

	size_t len = xstrlen(p);

	while (len && p[len - 1] == ' ')
		p[--len] = '\0';
	if (len > 1 && (*p == '"' || *p == '\'') && p[len - 1] == *p) {
		p[len - 1] = '\0';
		++p;
	}
	dst = p;
	for (const char *src = p; (*dst = *src); ++src, ++dst)
		if (*src == '\\' && src[1])
			*dst = *++src;
	if (!*p)
		return NULL;

	full = abspath(strcmp(p, "~") ? p : home, path, NULL); /* abspath() only knows "~/" */
	if (!full)
		return NULL;
	xstrsncpy(newpath, full, PATH_MAX);
	free(full);

	return !stat(newpath, &sb) && !S_ISDIR(sb.st_mode) ? xdirname(newpath) : newpath;
}

static bool handle_cmd(enum action sel, char *path, char *newpath)
{
	bool ret = FALSE;
	endselection(FALSE);

	if (sel == SEL_LAUNCH)
		return launch_app(newpath);

	setexports(path);

	/* Set nnn nesting level; LC_NNNLVL is forwarded by ssh (SendEnv LC_*) */
	char *tmp = getenv(env_cfg[NNNLVL]);
	int r = tmp ? atoi(tmp) : 0;

	setenv(env_cfg[NNNLVL], xitoa(r + 1), 1);
	setenv("LC_NNNLVL", xitoa(r + 1), 1);
	if (sel == SEL_PROMPT)
		ret = prompt_run();
	else
		spawn(shell, NULL, NULL, NULL, F_CLI);
	setenv(env_cfg[NNNLVL], xitoa(r), 1);
	unsetenv("LC_NNNLVL");
	return sel == SEL_PROMPT ? ret : TRUE;
}

static void dentfree(void)
{
	/* Shut down DU worker threads so they exit and we can join */
	if (g_state.duinit) {
		pthread_mutex_lock(&running_mutex);
		du_shutdown = true;
		for (size_t i = 0; i < du_task_len; ++i)
			free(du_tasks[i].path);
		du_task_len = 0;
		du_tasks_pending = 0;
		pthread_cond_broadcast(&work_cond);
		pthread_mutex_unlock(&running_mutex);
		for (int i = 0; i < num_du_threads; ++i)
			pthread_join(worker_tids[i], NULL);
	}

	free(pnamebuf);
	free(pdents);
	free(mark);

	/* Thread data cleanup */
	free(core_blocks);
	free(core_data);
	free(core_files);
	free(du_tasks);
}

static void du_pending_inc(du_group *group, bool inc_pending)
{
	if (inc_pending) {
		pthread_mutex_lock(&du_count_mutex);
		++group->pending;
		pthread_mutex_unlock(&du_count_mutex);
	}
}

static void du_pending_dec(du_group *group, bool inc_pending)
{
	if (inc_pending) {
		pthread_mutex_lock(&du_count_mutex);
		--group->pending;
		pthread_mutex_unlock(&du_count_mutex);
	}
}

static bool du_queue_task(const char *path, du_group *group, bool count_root, bool inc_pending)
{
	du_pending_inc(group, inc_pending);

	pthread_mutex_lock(&running_mutex);
	if (g_state.interrupt) {
		pthread_mutex_unlock(&running_mutex);
		du_pending_dec(group, inc_pending);
		return false;
	}

	if (du_task_len == du_task_cap) {
		size_t newcap = du_task_cap ? (du_task_cap << 1) : TASK_CAP_DU;
		du_task *tmp = realloc(du_tasks, newcap * sizeof(*du_tasks));
		if (!tmp) {
			pthread_mutex_unlock(&running_mutex);
			du_pending_dec(group, inc_pending);
			return false;
		}
		du_tasks = tmp;
		du_task_cap = newcap;
	}

	du_tasks[du_task_len++] = (du_task){
		.path = xstrdup(path),
		.group = group,
		.count_root = count_root,
	};
	if (!du_tasks[du_task_len - 1].path) {
		--du_task_len;
		pthread_mutex_unlock(&running_mutex);
		du_pending_dec(group, inc_pending);
		return false;
	}
	++du_tasks_pending;
	pthread_cond_signal(&work_cond);
	pthread_mutex_unlock(&running_mutex);

	return true;
}

/* Add blocks from stat to total */
static inline void add_blocks(blkcnt_t *tblocks, const struct stat *sb)
{
	if (cfg.apparentsz)
		*tblocks += sb->st_size;
	else if (sb->st_blocks)
		*tblocks += sb->st_blocks;
}

/* Stat entry only if not already cached */
static inline bool lazy_stat(int fd, const char *name, struct stat *sb, bool *valid)
{
	if (!*valid) {
		if (fstatat(fd, name, sb, AT_SYMLINK_NOFOLLOW) == -1)
			return false;
		*valid = true;
	}
	return true;
}

static void du_walk_dir(const char *root, du_group *group, bool count_root, ullong_t *tfiles, blkcnt_t *tblocks)
{
	struct stat sb_root;
	if (fstatat(AT_FDCWD, root, &sb_root, AT_SYMLINK_NOFOLLOW) == -1)
		return;
	if (!S_ISDIR(sb_root.st_mode))
		return;

	const dev_t root_dev = sb_root.st_dev;

	/* Count root dir itself */
	if (count_root) {
		add_blocks(tblocks, &sb_root);
		++(*tfiles);
	}

	DIR *dirp = opendir(root);
	if (!dirp)
		return;

	const int dfd = dirfd(dirp);
	struct dirent *dp;
	while ((dp = readdir(dirp)) && !g_state.interrupt) {
		if (selforparent(dp->d_name))
			continue;

		const unsigned char dtype = dp->d_type;
		bool is_dir = (dtype == DT_DIR);
		bool is_reg = (dtype == DT_REG);
		bool sb_valid = false;

		struct stat sb;
		if (dtype == DT_UNKNOWN) {
			if (fstatat(dfd, dp->d_name, &sb, AT_SYMLINK_NOFOLLOW) == -1)
				continue;
			sb_valid = true;
			is_dir = S_ISDIR(sb.st_mode);
			is_reg = S_ISREG(sb.st_mode);
		}

		/* Count blocks for directories and regular files */
		if (is_dir) {
			if (!lazy_stat(dfd, dp->d_name, &sb, &sb_valid))
				continue;
			add_blocks(tblocks, &sb);
		} else if (is_reg) {
			if (!lazy_stat(dfd, dp->d_name, &sb, &sb_valid))
				continue;
			/* Do not recount hard links */
			if (sb.st_size && (sb.st_nlink <= 1 || test_set_bit((uint_t)sb.st_ino)))
				add_blocks(tblocks, &sb);
		}

		++(*tfiles);

		/* Add subdirectories to task queue for worker threads */
		if (is_dir) {
			if (!lazy_stat(dfd, dp->d_name, &sb, &sb_valid))
				continue;
			if (sb.st_dev == root_dev) {
				char childbuf[PATH_MAX];
				mkpath(root, dp->d_name, childbuf);
				du_queue_task(childbuf, group, false, true);
			}
		}
	}

	closedir(dirp);
}

static void *du_worker_loop(void *p_data)
{
	thread_data *pdata = (thread_data *)p_data;
	const int core = (int)pdata->core;
	du_task task = {0};

#ifdef __linux__
#ifndef __TERMUX__
	/* Pin thread to specific CPU core for better cache locality and parallelism */
	cpu_set_t cpuset;
	CPU_ZERO(&cpuset);
	int num_cpus = (int)sysconf(_SC_NPROCESSORS_ONLN);
	if (num_cpus > 0)
		CPU_SET(core % num_cpus, &cpuset);
	pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset);
#endif
#endif

	for (;;) {
		pthread_mutex_lock(&running_mutex);
		while (du_task_len == 0 && !du_shutdown)
			pthread_cond_wait(&work_cond, &running_mutex);
		if (du_shutdown) {
			pthread_mutex_unlock(&running_mutex);
			return NULL;
		}

		task = du_tasks[--du_task_len];
		++active_threads;
		pthread_mutex_unlock(&running_mutex);

		ullong_t tfiles = 0;
		blkcnt_t tblocks = 0;
		if (!g_state.interrupt) /* Aborted: drain the queue without touching the disk */
			du_walk_dir(task.path, task.group, task.count_root, &tfiles, &tblocks);
		free(task.path);

		/* Aggregate into the shared group and finalize when done */
		pthread_mutex_lock(&du_count_mutex);
		task.group->blocks += tblocks;
		task.group->files += tfiles;
		if (task.group->pending > 0)
			--task.group->pending;
		bool done = (task.group->pending == 0);
		if (done) {
			if (task.group->entnum >= 0)
				pdents[task.group->entnum].blocks = task.group->blocks;

			if (!task.group->no_aggregate) {
				if (!task.group->mntpoint) {
					core_blocks[core] += task.group->blocks;
					core_files[core] += task.group->files;
				} else
					core_files[core] += 1;
			}
		}
		pthread_mutex_unlock(&du_count_mutex);
		if (done)
			free(task.group);

		pthread_mutex_lock(&running_mutex);
		--active_threads;
		if (du_tasks_pending > 0)
			--du_tasks_pending;
		pthread_cond_signal(&du_cond); /* signal instead of broadcast for better performance */
		pthread_mutex_unlock(&running_mutex);
	}
	/* not reached */
	return NULL;
}

/* Assign one subdirectory to a worker; subdirectories are scanned in parallel by the pool */
static void dirwalk(char *path, int entnum, bool mountpoint, bool no_aggregate)
{
	if (g_state.interrupt)
		return;

	du_group *group = calloc(1, sizeof(*group));
	if (!group)
		return;
	group->pending = 1;
	group->entnum = entnum;
	group->mntpoint = mountpoint;
	group->no_aggregate = no_aggregate;

	if (!du_queue_task(path, group, true, false)) {
		free(group);
		return;
	}

	if (first_call) {
		printmsg("^C aborts");
		refresh();
		first_call = FALSE;
	}
}

static bool prep_threads(void)
{
	if (!g_state.duinit) {
		long n = sysconf(_SC_NPROCESSORS_ONLN);

		/* Create one thread per CPU core for optimal parallelism */
		num_du_threads = (n > 0 && n <= NUM_DU_THREADS_MAX) ? (int)n : 4;
		if (num_du_threads < 2)
			num_du_threads = 2;
		du_shutdown = false;
		for (int i = 0; i < num_du_threads; ++i)
			work_ready[i] = false;
		active_threads = 0;
		du_task_len = 0;
		du_tasks_pending = 0;
		if (!du_task_cap)
			du_task_cap = TASK_CAP_DU;
		if (!du_tasks)
			du_tasks = calloc(du_task_cap, sizeof(*du_tasks));

		if (!core_blocks)
			core_blocks = calloc((size_t)num_du_threads, sizeof(blkcnt_t));
		if (!core_data)
			core_data = calloc((size_t)num_du_threads, sizeof(thread_data));
		if (!core_files)
			core_files = calloc((size_t)num_du_threads, sizeof(ullong_t));

		if (!core_blocks || !core_data || !core_files || !du_tasks) {
			printwarn(NULL);
			return FALSE;
		}
		for (int i = 0; i < num_du_threads; ++i) {
			core_data[i].core = (ushort_t)i;
			if (pthread_create(&worker_tids[i], NULL, du_worker_loop,
			    (void *)&core_data[i]) != 0) {
				du_shutdown = true;
				pthread_cond_broadcast(&work_cond);
				while (i--)
					pthread_join(worker_tids[i], NULL);
				printwarn(NULL);
				return FALSE;
			}
		}
#ifndef __APPLE__
		/* Increase current open file descriptor limit */
		max_openfds();
#endif
		g_state.duinit = TRUE;
	} else {
		memset(core_blocks, 0, (size_t)num_du_threads * sizeof(blkcnt_t));
		memset(core_data, 0, (size_t)num_du_threads * sizeof(thread_data));
		memset(core_files, 0, (size_t)num_du_threads * sizeof(ullong_t));
		pthread_mutex_lock(&running_mutex);
		for (size_t i = 0; i < du_task_len; ++i)
			free(du_tasks[i].path);
		du_task_len = 0;
		du_tasks_pending = 0;
		pthread_mutex_unlock(&running_mutex);
	}
	return TRUE;
}

/* Clear the hard link and dispatched dir bitmaps and get the worker threads ready */
static bool du_setup(void)
{
	ullong_t **bmps[] = {&ihashbmp, &dir_dispatched_bmp};

	for (size_t i = 0; i < ELEMENTS(bmps); ++i) {
		if (!*bmps[i]) {
			*bmps[i] = calloc(1, HASH_OCTETS << 3);
			if (!*bmps[i])
				return FALSE;
		} else
			memset(*bmps[i], 0, HASH_OCTETS << 3);
	}

	return prep_threads();
}

/* Block until the worker threads have finished every queued directory */
static void du_wait(void)
{
	pthread_mutex_lock(&running_mutex);
	while (du_tasks_pending)
		pthread_cond_wait(&du_cond, &running_mutex);
	pthread_mutex_unlock(&running_mutex);
}

#ifdef __APPLE__
/* Keeps the change time on volumes that do not record when an entry was added */
static void get_added_time(int fd, const char *name, struct entry *dentp)
{
	struct attrlist al = {.bitmapcount = ATTR_BIT_MAP_COUNT, .commonattr = ATTR_CMN_RETURNED_ATTRS | ATTR_CMN_ADDEDTIME};
	struct __attribute__((packed, aligned(4))) {
		uint32_t len;
		attribute_set_t got;
		struct timespec added;
	} buf;

	if (!getattrlistat(fd, name, &al, &buf, sizeof(buf), FSOPT_NOFOLLOW) && (buf.got.commonattr & ATTR_CMN_ADDEDTIME)) {
		dentp->sec = buf.added.tv_sec;
		dentp->nsec = (uint_t)buf.added.tv_nsec;
	}
}
#endif

/* Skip self and parent */
static inline bool selforparent(const char *path)
{
	return path[0] == '.' && (path[1] == '\0' || (path[1] == '.' && path[2] == '\0'));
}

enum { TYPE_ALL, TYPE_FILES, TYPE_DIRS };

static int dentfill(char *path, struct entry **ppdents)
{
	uchar_t entflags = 0;
	int flags = 0;
	struct dirent *dp;
	char *namep, *pnb, *buf;
	struct entry *dentp;
	size_t off = 0, namebuflen = NAMEBUF_INCR;
	struct stat sb_path, sb;
	DIR *dirp = opendir(path);

	ndents = 0;
	fitcount = -1;
	gtimesecs = time(NULL);
	localtime_r(&gtimesecs, &gtoday);

	DPRINTF_S(__func__);

	if (!dirp)
		return 0;

	int fd = dirfd(dirp);

	if (cfg.blkorder) {
		first_call = TRUE;
		num_files = 0;
		dir_blocks = 0;
		buf = g_buf;

		if (fstatat(fd, path, &sb_path, 0) == -1)
			goto exit;

		if (!du_setup())
			goto exit;

		attron_curctx();
	}

	char linkpath[PATH_MAX];

	if (cfg.normalgit) {
		if ((git_statuses.len = get_git_statuses(path)))
			if (!realpath(path, linkpath))
				printwarn(NULL);
	} else {
		git_statuses.len = 0;
		git_statuses.show = FALSE;
	}

	free_git_tracked();
	if (cfg.gitonly)
		get_git_tracked(path);

#if _POSIX_C_SOURCE >= 200112L
	posix_fadvise(fd, 0, 0, POSIX_FADV_SEQUENTIAL);
#endif

	dp = readdir(dirp);
	if (!dp)
		goto exit;

#if defined(__sun) || defined(__HAIKU__)
	flags = AT_SYMLINK_NOFOLLOW; /* no d_type */
#else
	if (cfg.blkorder || dp->d_type == DT_UNKNOWN) {
		/*
		 * Optimization added for filesystems which support dirent.d_type
		 * see readdir(3)
		 * Known drawbacks:
		 * - the symlink size is set to 0
		 * - the modification time of the symlink is set to that of the target file
		 */
		flags = AT_SYMLINK_NOFOLLOW;
	}
#endif

	do {
		namep = dp->d_name;

		if (selforparent(namep))
			continue;

		/* Tracked only lists dotfiles too; skipped entries still count in du mode */
		if (cfg.gitonly ? !(ntracked && bsearch(&namep, tracked, ntracked, sizeof(*tracked), namecmp))
				: (!cfg.showhidden && namep[0] == '.')) {
			if (!cfg.blkorder)
				continue;

			if (fstatat(fd, namep, &sb, AT_SYMLINK_NOFOLLOW) == -1)
				continue;

			/* Use resolved (dev,ino) for duplicate check (symlink-to-dir vs real dir) */
			struct stat sb_dir_h;
			if (S_ISLNK(sb.st_mode)) {
				sb_dir_h.st_mode = 0;
				fstatat(fd, namep, &sb_dir_h, 0);
			} else
				sb_dir_h = sb;

			if (S_ISDIR(sb_dir_h.st_mode)) {
				if (sb_path.st_dev == sb_dir_h.st_dev) { // NOLINT
					mkpath(path, namep, buf); // NOLINT
					bool first = test_set_bit_dir(sb_dir_h.st_dev, sb_dir_h.st_ino);
					dirwalk(buf, -1, FALSE, !first);

					if (g_state.interrupt)
						goto exit;
				}
				++num_files; /* Count directories */
			} else {
				/* Do not recount hard links */
				if (sb.st_size && S_ISREG(sb.st_mode) && (sb.st_nlink <= 1 || test_set_bit((uint_t)sb.st_ino)))
					dir_blocks += (cfg.apparentsz ? sb.st_size : sb.st_blocks);
				++num_files;
			}

			continue;
		}

		if (fstatat(fd, namep, &sb, flags) == -1) {
			if (flags || (fstatat(fd, namep, &sb, AT_SYMLINK_NOFOLLOW) == -1)) {
				/* Missing file */
				DPRINTF_U(flags);
				if (!flags) {
					DPRINTF_S(namep);
					DPRINTF_S(strerror(errno));
				}

				entflags = FILE_MISSING;
				memset(&sb, 0, sizeof(struct stat));
			} else /* Orphaned symlink */
				entflags = SYM_ORPHAN;
		}

#ifdef __APPLE__
		/* Finder-hidden files (e.g. ~/Library) follow the hidden toggle like dotfiles */
		if (!cfg.showhidden && !cfg.gitonly && (sb.st_flags & UF_HIDDEN))
			continue;
#endif

		if (ndents == total_dents) {
			if (cfg.blkorder) {
				pthread_mutex_lock(&running_mutex);
				while (du_tasks_pending)
					pthread_cond_wait(&du_cond, &running_mutex);
				pthread_mutex_unlock(&running_mutex);
			}

			total_dents += cfg.blkorder ? ENTRY_INCR_DU : ENTRY_INCR;
			*ppdents = xrealloc(*ppdents, total_dents * sizeof(**ppdents));
			if (!*ppdents) {
				free(pnamebuf);
				closedir(dirp);
				errexit();
			}
			DPRINTF_P(*ppdents);
		}

		/* If not enough bytes left to copy a file name of length NAME_MAX, re-allocate */
		if (namebuflen - off < NAME_MAX + 1) {
			namebuflen += NAMEBUF_INCR;

			pnb = pnamebuf;
			pnamebuf = (char *)xrealloc(pnamebuf, namebuflen);
			if (!pnamebuf) {
				free(*ppdents);
				closedir(dirp);
				errexit();
			}
			DPRINTF_P(pnamebuf);

			/* realloc() may result in memory move, we must re-adjust if that happens */
			if (pnb != pnamebuf) {
				dentp = *ppdents;
				dentp->name = pnamebuf;

				for (int count = 1; count < ndents; ++dentp, ++count)
					/* Current file name starts at last file name start + length */
					(dentp + 1)->name = (char *)((size_t)dentp->name + dentp->nlen);
			}
		}

		dentp = *ppdents + ndents;

		/* Selection file name */
		dentp->name = (char *)((size_t)pnamebuf + off);
		dentp->nlen = xstrsncpy(dentp->name, namep, NAME_MAX + 1);
		off += dentp->nlen;

		/* Copy other fields */
		if (cfg.timetype == T_MOD) {
			dentp->sec = sb.st_mtime;
			dentp->nsec = NSEC_MTIME(sb);
		} else if (cfg.timetype == T_ACCESS) {
			dentp->sec = sb.st_atime;
			dentp->nsec = NSEC_ATIME(sb);
		} else {
			dentp->sec = sb.st_ctime;
			dentp->nsec = NSEC_CTIME(sb);
#ifdef __APPLE__
			if (cfg.timetype == T_ADDED)
				get_added_time(fd, namep, dentp);
#endif
		}

		if ((gtimesecs - sb.st_mtime <= 300) || (gtimesecs - sb.st_ctime <= 300))
			entflags |= FILE_YOUNG;

#if !(defined(__sun) || defined(__HAIKU__))
		if (!flags && dp->d_type == DT_LNK) {
			 /* Do not add sizes for links */
			dentp->mode = (sb.st_mode & ~S_IFMT) | S_IFLNK;
			dentp->size = listpath ? sb.st_size : 0;
		} else {
			dentp->mode = sb.st_mode;
			dentp->size = sb.st_size;
		}
#else
		dentp->mode = sb.st_mode;
		dentp->size = sb.st_size;
#endif

#ifndef NOUG
		dentp->uid = sb.st_uid;
		dentp->gid = sb.st_gid;
#endif

		dentp->dusz = 0; /* The slot may have held a D total before the reload */
		dentp->flags = S_ISDIR(sb.st_mode) ? 0 : ((sb.st_nlink > 1) ? HARD_LINK : 0);
		if (entflags) {
			dentp->flags |= entflags;
			entflags = 0;
		}

		if (cfg.blkorder) {
			/* Use resolved (dev,ino) for duplicate check so symlink-to-dir and real dir count once when at / */
			struct stat sb_dir;
			if (S_ISLNK(sb.st_mode)) {
				sb_dir.st_mode = 0;
				fstatat(fd, namep, &sb_dir, 0);
			} else
				sb_dir = sb;

			if (S_ISDIR(sb_dir.st_mode)) {
				mkpath(path, namep, buf); // NOLINT

				/* Need to show the disk usage of this dir; skip adding to totals if same dir already dispatched (e.g. symlink) */
				bool first = test_set_bit_dir(sb_dir.st_dev, sb_dir.st_ino);
				dirwalk(buf, ndents, (sb_path.st_dev != sb_dir.st_dev), !first); // NOLINT

				if (g_state.interrupt)
					goto exit;
				++num_files; /* Count directories */
			} else {
				dentp->blocks = (cfg.apparentsz ? sb.st_size : sb.st_blocks);
				/* Do not recount hard links */
				if (sb.st_size && S_ISREG(sb.st_mode) && (sb.st_nlink <= 1 || test_set_bit((uint_t)sb.st_ino)))
					dir_blocks += dentp->blocks;
				++num_files;
			}
		}

		if (flags) {
			/* Flag if this is a dir or symlink to a dir */
			if (S_ISLNK(sb.st_mode)) {
				sb.st_mode = 0;
				fstatat(fd, namep, &sb, 0);
			}

			if (S_ISDIR(sb.st_mode))
				dentp->flags |= DIR_OR_DIRLNK;
#if !(defined(__sun) || defined(__HAIKU__)) /* no d_type */
		} else if (dp->d_type == DT_DIR || ((dp->d_type == DT_LNK
			   || dp->d_type == DT_UNKNOWN) && S_ISDIR(sb.st_mode))) {
			dentp->flags |= DIR_OR_DIRLNK;
#endif
		}

		if (git_statuses.len) {
			char dentpath[PATH_MAX];
			size_t pathlen = mkpath(linkpath, dentp->name, dentpath);
			dentp->git_status[0][0] = dentp->git_status[1][0] = ' ';
			dentp->git_status[0][1] = dentp->git_status[1][1] = '\0';

			if (dentp->flags & DIR_OR_DIRLNK) {
				char prefix[PATH_MAX];
				memccpy(prefix, dentpath, '\0', PATH_MAX);
				prefix[pathlen - 1] = '/';

				for (size_t i = 0; i < git_statuses.len; ++i)
					if (is_prefix(git_statuses.statuses[i].path, prefix, pathlen)) {
						if (gitdim && git_statuses.statuses[i].status[0] == '!') {
							/* Only an ignored directory itself is dim, not its parents */
							if (git_statuses.statuses[i].path[pathlen] == '\0')
								dentp->flags |= FILE_IGNORED;
							continue;
						}
						set_git_status(dentp->git_status, i);
					}
			} else {
				for (size_t i = 0; i < git_statuses.len; ++i)
					if (!xstrcmp(git_statuses.statuses[i].path, dentpath)) {
						if (gitdim && git_statuses.statuses[i].status[0] == '!')
							dentp->flags |= FILE_IGNORED;
						else
							set_git_status(dentp->git_status, i);
						break;
					}
			}
		}

		++ndents;
	} while ((dp = readdir(dirp)));

exit:
	if (g_state.duinit && cfg.blkorder) {
		du_wait();

		attroff_curctx();
		for (int i = 0; i < num_du_threads; ++i) {
			num_files += core_files[i];
			dir_blocks += core_blocks[i];
		}
	}

	/* Should never be null */
	if (closedir(dirp) == -1)
		errexit();

	if (cfg.typeview == TYPE_ALL)
		return ndents;

	/* Drop the other type only now: du totals count every entry */
	int kept = 0;

	for (int r = 0; r < ndents; ++r)
		if (!IS_DIR_OR_DIRLNK(*ppdents + r) == (cfg.typeview == TYPE_FILES))
			(*ppdents)[kept++] = (*ppdents)[r];

	return kept;
}

/* D: disk usage of the selected entries in the listing, else of the hovered one; directories show it in the size column */
static __attribute__((noinline)) void dusel(char *path) /* kept out of line: inlined into the main loop it costs 800 bytes more */
{
	fitcount = -1; /* The sizes change */

	char buf[PATH_MAX];
	bool anysel = FALSE;
	off_t total = 0;

	for (int r = 0; r < ndents; ++r)
		anysel |= (pdents[r].flags & FILE_SELECTED) != 0;

	if (!ndents || !du_setup())
		return;

	first_call = TRUE;
	for (int r = 0; r < ndents && !g_state.interrupt; ++r) {
		struct stat sb;

		if (!(anysel ? (pdents[r].flags & FILE_SELECTED) : r == cur))
			continue;

		mkpath(path, pdents[r].name, buf);
		if (IS_DIR_OR_DIRLNK(&pdents[r])) {
			dirwalk(buf, r, FALSE, TRUE);
			pdents[r].dusz = 1;
		} else if (!lstat(buf, &sb)) /* Files only add to the total */
			total += cfg.apparentsz ? sb.st_size : (off_t)sb.st_blocks << blk_shift;
	}

	du_wait();

	if (g_state.interrupt) { /* Aborted: the sizes are partial */
		g_state.interrupt = 0;
		for (int r = 0; r < ndents; ++r)
			pdents[r].dusz = 0;
		return;
	}

	for (int r = 0; r < ndents; ++r)
		if (pdents[r].dusz) {
			pdents[r].size = (off_t)pdents[r].blocks << blk_shift;
			/* Earlier D results stay in the listing but not in this total */
			if (anysel ? (pdents[r].flags & FILE_SELECTED) : r == cur)
				total += pdents[r].size;
		}

	cfg.hidedusz = 0; /* D totals show again, even with I hiding sizes */
	redraw(path);
	statusbar(path);
	if (!cfg.showdetail)
		printmsg(coolsize(total)); /* There is no size column */
}

static void populate(char *path, char *lastname)
{
#ifdef DEBUG
	struct timespec ts1, ts2;

	clock_gettime(CLOCK_REALTIME, &ts1); /* Use CLOCK_MONOTONIC on FreeBSD */
#endif

	ndents = dentfill(path, &pdents);
	if (!ndents)
		return;

#ifndef NOSORT
	ENTSORT(pdents, ndents, entrycmpfn);
#endif

#ifdef DEBUG
	clock_gettime(CLOCK_REALTIME, &ts2);
	DPRINTF_U(ts2.tv_nsec - ts1.tv_nsec);
#endif

	/* Find cur from history */
	/* No NULL check for lastname, always points to an array */
	move_cursor(*lastname ? dentfind(lastname, ndents) : 0, 0);

	// Force full redraw
	last_curscroll = -1;
}

#ifndef NOFIFO
static int open_fifo(void)
{
	int flags = O_WRONLY | O_NONBLOCK | O_CLOEXEC;
	struct stat sb;

#ifdef O_NOFOLLOW
	flags |= O_NOFOLLOW;
#endif

	int fd = open(fifopath, flags);
	if (fd == -1)
		return -1;

	if (fstat(fd, &sb) == -1 || !S_ISFIFO(sb.st_mode)) {
		close(fd);
		errno = EINVAL;
		return -1;
	}

	return fd;
}

static void notify_fifo(bool force)
{
	if (!fifopath)
		return;

	if (fifofd == -1) {
		fifofd = open_fifo();
		if (fifofd == -1) {
			if (errno != ENXIO)
				/* Unexpected error, the FIFO file might have been removed */
				/* We give up FIFO notification */
				fifopath = NULL;
			return;
		}
	}

	static struct entry lastentry;

	if (!force && !memcmp(&lastentry, &pdents[cur], sizeof(struct entry))) // NOLINT
		return;

	lastentry = pdents[cur];

	char path[PATH_MAX];
	size_t len = mkpath(g_ctx[cfg.curctx].c_path, ndents ? pdents[cur].name : "", path);

	path[len - 1] = '\n';

	ssize_t ret = write(fifofd, path, len);

	if (ret != (ssize_t)len && !(ret == -1 && (errno == EAGAIN || errno == EPIPE))) {
		DPRINTF_S(strerror(errno));
	}
}

static void send_to_explorer(int *presel)
{
	if (nselected) {
		int fd = open_fifo();
		if ((fd == -1) || (seltofile(fd, NULL, NEWLINE) != (size_t)(selbufpos)))
			printwarn(presel);
		else {
			resetselind();
			clearselection();
		}
		if (fd >= 0)
			close(fd);
	} else
		notify_fifo(TRUE); /* Send opened path to NNN_FIFO */
}
#endif

static void move_cursor(int target, int ignore_scrolloff)
{
	target = MAX(0, MIN(ndents - 1, target));
	last_curscroll = curscroll;
	last = cur;
	cur = target;

	if (!ignore_scrolloff) {
		int delta = target - last;
		int scrolloff = MIN(SCROLLOFF, ONSCREEN >> 1);

		/*
		 * When ignore_scrolloff is 1, the cursor can jump into the scrolloff
		 * margin area, but when ignore_scrolloff is 0, act like a boa
		 * constrictor and squeeze the cursor towards the middle region of the
		 * screen by allowing it to move inward and disallowing it to move
		 * outward (deeper into the scrolloff margin area).
		 */
		if (((cur < (curscroll + scrolloff)) && delta < 0)
		    || ((cur > (curscroll + ONSCREEN - scrolloff - 1)) && delta > 0))
			curscroll += delta;
	}
	curscroll = MIN(curscroll, MIN(cur, ndents - ONSCREEN));
	curscroll = MAX(curscroll, MAX(cur - (ONSCREEN - 1), 0));

#ifndef NOFIFO
	if (!g_state.fifomode)
		notify_fifo(FALSE); /* Send hovered path to NNN_FIFO */
#endif
}

/* Move cursor to the entry following the current one, wrapping via ndents */
static void move_cursor_next(void)
{
	move_cursor((cur + 1) % ndents, 0);
}

static void handle_screen_move(enum action sel)
{
	switch (sel) {
	case SEL_NEXT:
		if (cfg.rollover || (cur != ndents - 1))
			move_cursor_next();
		break;
	case SEL_PREV:
		if (cfg.rollover || cur)
			move_cursor((cur + ndents - 1) % ndents, 0);
		break;
	case SEL_PGDN:
		move_cursor(curscroll + (ONSCREEN - 1), 1);
		curscroll += ONSCREEN - 1;
		break;
	case SEL_CTRL_D:
		move_cursor(curscroll + (ONSCREEN - 1), 1);
		curscroll += ONSCREEN >> 1;
		break;
	case SEL_PGUP:
		move_cursor(curscroll, 1);
		curscroll -= ONSCREEN - 1;
		break;
	case SEL_CTRL_U:
		move_cursor(curscroll, 1);
		curscroll -= ONSCREEN >> 1;
		break;
	case SEL_JUMP:
	{
		char *input = xreadline(NULL, "Jump (+n/-n/n): ");

		if (!input || !*input)
			break;
		if (input[0] == '-') {
			cur -= atoi(input + 1);
			if (cur < 0)
				cur = 0;
		} else if (input[0] == '+') {
			cur += atoi(input + 1);
			if (cur >= ndents)
				cur = ndents - 1;
		} else {
			int index = atoi(input);

			if ((index < 1) || (index > ndents))
				break;
			cur = index - 1;
		}
		move_cursor(cur, 1);
		curscroll -= ONSCREEN >> 1;
		break;
	}
	case SEL_HOME:
		move_cursor(0, 1);
		break;
	case SEL_END:
		move_cursor(ndents - 1, 1);
		break;
	case SEL_YOUNG:
	{
		for (int r = cur;;) {
			if (++r >= ndents)
				r = 0;
			if (r == cur)
				break;
			if (pdents[r].flags & FILE_YOUNG) {
				move_cursor(r, 0);
				break;
			}
		}
		break;
	}
	default: /* case SEL_FIRST */
	{
		int c = get_input(messages[MSG_FIRST]);

		if (!c)
			break;

		c = TOUPPER(c);

		int r = (c == TOUPPER(*pdents[cur].name)) ? (cur + 1) : 0;

		for (; r < ndents; ++r) {
			if (((c == '\'') && !(pdents[r].flags & DIR_OR_DIRLNK))
			    || (c == TOUPPER(*pdents[r].name))) {
				move_cursor((r) % ndents, 0);
				break;
			}
		}
		break;
	}
	}
}

/* True if the first word of cmd is an executable file, given by path or found on PATH (no shell, so no aliases) */
static bool cmd_exists(const char *cmd)
{
	char name[NAME_MAX + 1], full[PATH_MAX];
	size_t n = strcspn(cmd, " \t");

	if (!n || n >= sizeof(name))
		return FALSE;

	memcpy(name, cmd, n);
	name[n] = '\0';

	if (strchr(name, '/'))
		return access(name, X_OK) == 0;

	for (const char *p = getenv("PATH"); p && *p;) {
		int l = (int)strcspn(p, ":");

		snprintf(full, sizeof(full), "%.*s/%s", l ? l : 1, l ? p : ".", name); /* Empty entry is cwd */
		if (access(full, X_OK) == 0)
			return TRUE;

		p += l;
		if (*p == ':')
			++p;
	}

	return FALSE;
}

/* Returns TRUE if the command was started as a detached GUI app */
static bool handle_openwith(const char *path, const char *name, char *newpath, char *tmp)
{
	/* Confirm if app is CLI or GUI */
	int r = get_input(messages[MSG_CLI_MODE]);
	bool gui = (r == 'g' || r == '\r');

	/* A GUI app is detached with no terminal: stdin too, or a terminal app left behind would steal keystrokes */
	r = (r == 'c' ? F_CLI : (gui ? (F_NOWAIT | F_NOTRACE | F_NOSTDIN | F_MULTI) : 0));
	if (r) {
		mkpath(path, name, newpath);
		spawn(tmp, newpath, NULL, NULL, r);
	}

	return gui;
}

static void copynextname(char *lastname)
{
	if (cur) {
		cur += (cur != (ndents - 1)) ? 1 : -1;
		copycurname(lastname);
	} else
		lastname[0] = '\0';
}

static int handle_context_switch(enum action sel)
{
	int r = -1;

	switch (sel) {
	case SEL_CYCLE: // fallthrough
	case SEL_CYCLER:
		/* visit next and previous contexts */
		r = cfg.curctx;
		if (sel == SEL_CYCLE)
			do
				r = (r + 1) & ~CTX_MAX;
			while (!g_ctx[r].c_cfg.ctxactive);
		else {
			do /* Attempt to create a new context */
				r = (r + 1) & ~CTX_MAX;
			while (g_ctx[r].c_cfg.ctxactive && (r != cfg.curctx));

			if (r == cfg.curctx) /* If all contexts are active, reverse cycle */
				do
					r = (r + (CTX_MAX - 1)) & (CTX_MAX - 1);
				while (!g_ctx[r].c_cfg.ctxactive);
		} // fallthrough
	default: /* SEL_CTXN */
		if (sel >= SEL_CTX1) /* CYCLE keys are lesser in value */
			r = sel - SEL_CTX1; /* Save the next context id */

		if (cfg.curctx == r) {
			if (sel == SEL_CYCLE)
				(r == CTX_MAX - 1) ? (r = 0) : ++r;
			else if (sel == SEL_CYCLER)
				(r == 0) ? (r = CTX_MAX - 1) : --r;
			else
				return -1;
		}
	}

	return r;
}

static void reset_sort_flags(void)
{
	cfg.timeorder = 0;
	cfg.sizeorder = 0;
	cfg.apparentsz = 0;
	cfg.blkorder = 0;
	cfg.extnorder = 0;
}

static int set_sort_flags(int r)
{
	bool session = (r == '\0');
	bool reverse = FALSE;

	if (ISUPPER_(r) && (r != 'R') && (r != 'C')) {
		reverse = TRUE;
		r = TOLOWER(r);
	}

	/* Set the correct input in case of a session load */
	if (session) {
		if (cfg.apparentsz) {
			cfg.apparentsz = 0;
			r = 'a';
		} else if (cfg.blkorder) {
			cfg.blkorder = 0;
			r = 'd';
		}

		/* Ensure function pointers are in sync with cfg. */
		entrycmpfn = cfg.reverse ? &reventrycmp : &entrycmp;
		namecmpfn = cfg.version ? &xstrverscasecmp : &xstricmp;
	}

	switch (r) {
	case 'a': /* Apparent du */
		cfg.apparentsz ^= 1;
		if (cfg.apparentsz) {
			cfg.blkorder = 1;
			blk_shift = 0;
		} else
			cfg.blkorder = 0;
		// fallthrough
	case 'd': /* Disk usage */
		if (r == 'd') {
			if (!cfg.apparentsz)
				cfg.blkorder ^= 1;
			cfg.apparentsz = 0;
			blk_shift = ffs(S_BLKSIZE) - 1;
		}

		if (cfg.blkorder)
			cfg.showdetail = 1;
		cfg.timeorder = 0;
		cfg.sizeorder = 0;
		cfg.extnorder = 0;
		if (!session) {
			cfg.reverse = 0;
			entrycmpfn = &entrycmp;
		}
		endselection(TRUE); /* We are going to reload dir */
		break;
	case 'c':
		reset_sort_flags();
		cfg.reverse = 0;
		cfg.version = 0;
		entrycmpfn = &entrycmp;
		namecmpfn = &xstricmp;
		break;
	case 'e': /* File extension */
		reset_sort_flags();
		cfg.extnorder = 1;
		cfg.reverse = 0;
		entrycmpfn = &entrycmp;
		break;
	case 'r': /* Reverse sort */
		cfg.reverse ^= 1;
		entrycmpfn = cfg.reverse ? &reventrycmp : &entrycmp;
		break;
	case 's': /* File size */
		reset_sort_flags();
		cfg.sizeorder = 1;
		cfg.reverse = 0;
		entrycmpfn = &entrycmp;
		break;
#ifdef __APPLE__
	case 'w': /* Time, by when added: for NNN_ORDER and -T */
		cfg.timetype = T_ADDED;
		// fallthrough
#endif
	case 't': /* Time */
		reset_sort_flags();
		cfg.timeorder = 1;
		cfg.reverse = 0;
		entrycmpfn = &entrycmp;
		break;
	case 'v': /* Version */
		cfg.version ^= 1;
		namecmpfn = cfg.version ? &xstrverscasecmp : &xstricmp;
		reset_sort_flags();
		break;
	default:
		return 0;
	}

	if (reverse) {
		cfg.reverse = 1;
		entrycmpfn = &reventrycmp;
	}

	cfgsort[cfg.curctx] = (uchar_t)r;

	return r;
}

/* The key of the sort in effect, from the flags so that NNN_ORDER, -T and sessions show too */
static char sort_curkey(void)
{
	return cfg.timeorder ? 't' : cfg.sizeorder ? 's' : cfg.extnorder ? 'e'
	       : cfg.apparentsz ? 'a' : cfg.blkorder ? 'd' : cfg.version ? 'v' : 'c';
}

/* Sort choices as pills, the current sort ('n'ame when none is set) being the default */
static void build_sortprompt(void)
{
	static const char keys[] = "adestvc";
	static const char * const labels[] = {
		"'a'pparent", "'d'isk", "'e'xt", "'s'ize", "'t'ime", "'v'er", "'n'ame"
	};
	const char curkey = sort_curkey();
	/* The current pill ends with an arrow, its actual direction (time, size and disk usage run descending unless reversed) */
	const bool desc = (cfg.timeorder || cfg.sizeorder || cfg.blkorder) != (cfg.reverse != 0);
	char *o = sortprompt;

	for (size_t i = 0; i < ELEMENTS(labels); ++i) {
		const bool now = keys[i] == curkey;

		o += snprintf(o, sizeof(sortprompt) - (size_t)(o - sortprompt), "%s%s%s%s/",
			      now ? "[" : "", labels[i], now ? (desc ? " \u2193" : " \u2191") : "", now ? "]" : "");
	}
	o[-1] = '?'; /* The last pill ends the spec */
}

static bool set_time_type(int *presel)
{
	bool ret = FALSE;
	static const char * const names[] = {"'a'ccess", "'c'hange", "'m'od", "a'd'ded"};
	size_t len = 0;

	for (uint_t i = 0; i < sizeof(TIME_KEYS) - 1; ++i)
		len += snprintf(timeprompt + len, sizeof(timeprompt) - len,
				i == cfg.timetype ? "%s[%s]" : "%s%s", i ? "/" : "", names[i]);
	xstrsncpy(timeprompt + len, "?", sizeof(timeprompt) - len);

	int r = get_input_in(timeprompt, TIME_KEYS "\r");

	if (r == '\r') /* Enter picks the current one */
		r = (uchar_t)TIME_KEYS[cfg.timetype];

	if (r == ESC) {
		cancelled();
		return FALSE;
	}

	r = (int)(strchr(TIME_KEYS, r) - TIME_KEYS);
	if (cfg.timetype != r) {
		cfg.timetype = r;

		if (cfg.filtermode || g_ctx[cfg.curctx].c_fltr[1])
			*presel = FILTER;

		ret = TRUE;
	} else
		printwait(messages[MSG_NOCHANGE], presel);

	return ret;
}

/* Full file name as a pill, truncated to the remaining width (uses g_buf) */
static void pill_name(const char *name)
{
	int avail = xcols - getcurx(stdscr) - PILL_EXTRA;

	if (avail < 4)
		return;

	pill_open();
#ifndef NOLC
	addwstr(unescape(name, avail));
#else
	addstr(unescape(name, avail + 1));
#endif
	pill_close();
}

static void statusbar(char *path)
{
	int i = 0, len = 0;
	char *ptr;
	pEntry pent = &pdents[cur];

	if (hidestatus) {
		tolastln();
		clrtoeol();
		return;
	}

	if (!ndents) {
		printmsg("0/0");
		return;
	}

	/* Get the file extension for regular files */
	if (S_ISREG(pent->mode)) {
		i = (int)pent->nlen - 1;
		ptr = xextension(pent->name, i);
		if (ptr)
			len = i - (ptr - pent->name);
		if (!ptr || len > 5 || len < 2)
			ptr = "\b";
	} else
		ptr = "\b";

	attron_curctx();

	if (cfg.fileinfo && get_output("file", "-b", pdents[cur].name, -1, FALSE))
		mvaddstr(xlines - 2, 2, g_buf);

	tolastln();

	/* Segments (counter, time, perms, size) become pills; narrow lines drop the ones that do not fit */
	bool segs = pills_on();

	if (segs) {
		pill_open();
		printw("%d/%d", cur + 1, ndents);
		pill_close();
	} else
		printw("%d/%d ", cur + 1, ndents);

	if (g_state.selmode || nselected) {
		if (pill)
			pill_open();
		else {
			attron(A_REVERSE);
			addch(' ');
		}
		if (g_state.rangesel)
			addch('*');
		else if (g_state.selmode)
			addch('+');
		if (nselected)
			addstr(xitoa(nselected));
		if (pill)
			pill_close();
		else {
			addch(' ');
			attroff(A_REVERSE);
			addstr("  ");
		}
	}

	if (filterset()) { /* The applied filter, cut to fit */
		wchar_t wfltr[21];
		size_t n = mbstowcs(wfltr, g_ctx[cfg.curctx].c_fltr + 1, ELEMENTS(wfltr) - 1);

		if (n != (size_t)-1 && getcurx(stdscr) + (int)n + PILL_EXTRA + 2 < xcols) {
			if (segs)
				pill_open();
			addstr(FILTER_MARK);
			addnwstr(wfltr, n);
			if (segs)
				pill_close();
			else
				addch(' ');
		}
	}

	if (cfg.blkorder) { /* du mode */
		char buf[24];

		xstrsncpy(buf, coolsize(dir_blocks << blk_shift), 12);

		printw("%cu:%s avail:%s files:%llu %lluB %s\n",
		       (cfg.apparentsz ? 'a' : 'd'), buf, coolsize(get_fs_info(path, VFS_AVAIL)),
		       num_files, (ullong_t)pent->blocks << blk_shift, ptr);
	} else { /* light or detail mode */
		char sort[] = "\0\0\0\0\0";
		bool hassort = getorderstr(sort);
		bool lnk = S_ISLNK(pent->mode);

		/* Segments in NNN_STATUS order; with pills a segment that no longer fits ends the line */
		for (const char *s = statusorder; *s; s++) {
			const char *txt = NULL;
			int w = 0;

			switch (*s) {
			case 'f': /* Filter mode and sort flags share one segment */
				g_buf[0] = '\0';
				if (cfg.filtermode)
					xstrsncpy(g_buf, "F", 2);
				if (hassort)
					xstrsncpy(g_buf + strlen(g_buf), sort, sizeof(sort));
				if (!g_buf[0]) {
					if (!segs)
						addch(' ');
					continue;
				}
				txt = g_buf;
				break;
			case 't':
				w = TIME_COLS_ISO;
				break;
			case 'p':
				txt = get_lsperms(pent->mode);
				break;
#ifndef NOUG
			case 'o':
				if (!g_state.uidgid)
					continue;
				i = snprintf(g_buf, 128, "%s", getpwname(pent->uid));
				snprintf(g_buf + i, 128, ":%s", getgrname(pent->gid));
				txt = g_buf;
				break;
#endif
			case 's':
				if (lnk && cfg.fileinfo)
					continue;
				if (lnk) {
					i = readlink(pent->name, g_buf, PATH_MAX);
					txt = coolsize(i >= 0 ? i : pent->size); /* Show symlink size */
				} else
					txt = coolsize(pent->size);
				break;
			case 'n':
				break;
			default:
				continue;
			}

			if (txt)
				w = strlen(txt);

			/* Pill: caps and gap are PILL_EXTRA more columns; keep the last column free */
			if (segs && *s != 'n' && getcurx(stdscr) + w + PILL_EXTRA >= xcols)
				break;

			if (*s == 'n') {
				if (lnk) { /* Symlink target in place of the name */
					if (cfg.fileinfo)
						continue;
					if (segs) { /* Target in an orange message pill */
						char tgt[PATH_MAX + 4] = "-> ";

						i = readlink(pent->name, tgt + 3, PATH_MAX - 1);
						if (i > 0) {
							tgt[i + 3] = '\0';
							if (msgcolor)
								attron(COLOR_PAIR(C_MSG));
							pill_name(tgt);
							if (msgcolor)
								attroff(COLOR_PAIR(C_MSG));
						}
						continue;
					}
					i = readlink(pent->name, g_buf, PATH_MAX);
					if (i > 1) {
						int y;

						addstr("->");
						getyx(stdscr, len, y);
						i = MIN(i, xcols - y);
						g_buf[i] = '\0';
						addstr(g_buf);
					}
					continue;
				}
				if (segs)
					pill_name(pent->name);
				else
					addstr(ptr);
				if (pent->flags & HARD_LINK) {
					struct stat sb;

					if (stat(pent->name, &sb) != -1) {
						addch(' ');
						addstr(xitoa((int)sb.st_nlink)); /* Show number of links */
						addch('-');
						addstr(xitoa((int)sb.st_ino)); /* Show inode number */
					}
				}
				continue;
			}

			if (segs)
				pill_open();
			if (*s == 't') { /* Always in full, whatever the listing shows */
				struct tm t;

				localtime_r(&pent->sec, &t);
				printw("%s-%02d-%02d %02d:%02d", xitoa(t.tm_year + 1900),
				       t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min);
			} else
				addstr(txt);
			if (segs)
				pill_close();
			else if (*s != 'f')
				addch(' ');
		}
		clrtoeol();
	}

	attroff_curctx();
	/* Place HW cursor on current for Braille systems */
	tocursor();
}

/* Marker before the hovered entry in detail mode */
static inline void markhovered(void)
{
	if (cfg.showdetail && ndents) {
		tocursor();
		if (!hovermark)
			return;
		addch('|');
	}
}

static int splitcol; /* The preview pane border, set by redraw() */
#define PREVIEW_BORDER_COL splitcol
#define PREVIEW_COL        (PREVIEW_BORDER_COL + 2)
#define PREVIEW_WIDTH      (xcols - PREVIEW_COL - 1)
#define MIN_PREVIEW_COLS   40
#define PREVIEW_FITS       (xcols - (xcols / 2) - 3 >= MIN_PREVIEW_COLS) /* At an even split */
#define PREVIEW_MAX_LINE   4096

/* Check if a file is likely text by reading initial bytes */
static bool is_text_file(const char *fpath)
{
	int fd = open(fpath, O_RDONLY);
	if (fd == -1)
		return FALSE;

	unsigned char buf[512];
	ssize_t n = read(fd, buf, sizeof(buf));
	close(fd);

	if (n <= 0)
		return FALSE;

	/* Reject known binary magic signatures: PDF, images, archives, ELF, audio, Mach-O, SQLite */
	static const char * const magics[] = {"%PDF", "\x89PNG", "GIF8", "\xFF\xD8\xFF", "PK\x03\x04",
		("\x7F" "ELF"), "\x1F\x8B", "BM", "RIFF", "OggS", "fLaC", "ID3", "\xFE\xED\xFA",
		("\xFD" "7zXZ"), "7z\xBC\xAF\x27\x1C", "SQLite"};

	for (size_t i = 0; i < sizeof(magics) / sizeof(magics[0]); ++i) {
		size_t len = xstrlen(magics[i]);

		if ((size_t)n >= len && !memcmp(buf, magics[i], len))
			return FALSE;
	}

	/* MP3 sync word (needs mask check) */
	if (n >= 2 && buf[0] == 0xFF && (buf[1] & 0xE0) == 0xE0)
		return FALSE;

	/* Check for NUL bytes and non-text control characters */
	for (ssize_t i = 0; i < n; ++i) {
		unsigned char c = buf[i];
		if (c == '\0')
			return FALSE;
		/* Reject most control chars except common text ones */
		if (c < 0x20 && c != '\n' && c != '\r' && c != '\t'
		    && c != '\f' && c != '\033') /* ESC for ANSI */
			return FALSE;
	}

	return TRUE;
}

static const char * const tarexts[] = {"tar", "tgz", "tbz", "tbz2", "txz", "tzst", "7z", "rar", "iso"};
static const char * const zipexts[] = {"zip", "jar"};

/* The output of argv, NULL if it cannot be run */
static FILE *spawn_read(char *const argv[], pid_t *pid)
{
	int fd = spawn_pipe(argv, pid, FALSE);
	FILE *fp = fd < 0 ? NULL : fdopen(fd, "r");

	if (!fp && fd >= 0)
		close(fd);
	return fp;
}

/* str on as many rows from row on as it needs, keeping the bottom lines; returns the next row */
static int preview_wrap(int row, const char *str, int width)
{
	int len = xstrlen(str), off = 0;

	do {
		mvaddnstr(row++, PREVIEW_COL, str + off, width);
		off += width;
	} while (off < len && row < xlines - 2);
	return row;
}

/* The lines of fp, tabs as spaces; one in ESC[1m ... ESC[0m is bold. FALSE if there is none */
static bool preview_lines(FILE *fp, int width)
{
	char line[PREVIEW_MAX_LINE];
	int row = 1;

	while (row < xlines - 2 && fgets(line, sizeof(line), fp)) {
		size_t len = xstrlen(line);

		while (len && (line[len - 1] == '\n' || line[len - 1] == '\r'))
			line[--len] = '\0';

		bool bold = !strncmp(line, "\033[1m", 4);

		if (bold) {
			memmove(line, line + 4, len - 3);
			len -= 4;
			if (len >= 4 && !strcmp(line + len - 4, "\033[0m"))
				line[len -= 4] = '\0';
		}

		for (size_t i = 0; i < len; ++i)
			if (line[i] == '\t')
				line[i] = ' ';

		if (bold)
			attron(A_BOLD);
		row = preview_wrap(row, line, width);
		attroff(A_BOLD);
	}
	return row > 1;
}

/* Names in an archive, as many as fit; FALSE if the file is not one tar or unzip can list */
static bool preview_archive(const char *fpath, int width, int rows)
{
	const char *ext = strrchr(fpath, '.');
	bool zip = HAS_EXT(fpath, zipexts);
	/* Compressed tarballs: .tar.gz, .tar.xz, ... */
	bool tar = HAS_EXT(fpath, tarexts) || (ext && ext - fpath >= 4 && strstr(fpath, ".tar.") == ext - 4);

	if (!zip && !tar)
		return FALSE;

	char *argv[] = {zip ? "unzip" : "tar", zip ? "-Z1" : "-tf", (char *)fpath, NULL};
	pid_t pid;
	FILE *fp = spawn_read(argv, &pid);

	if (!fp)
		return FALSE;

	char line[PREVIEW_MAX_LINE];
	int n = 0;

	while (n < rows && fgets(line, sizeof(line), fp)) {
		size_t len = xstrlen(line);

		if (len && line[len - 1] == '\n')
			line[--len] = '\0';
		if (n == rows - 1 && fgetc(fp) != EOF) { /* One more than fits */
			attron(A_DIM);
			mvaddstr(1 + n++, PREVIEW_COL, "...");
			attroff(A_DIM);
			break;
		}
		if (len && line[len - 1] == '/')
			attron(A_BOLD);
		mvaddnstr(1 + n++, PREVIEW_COL, line, width);
		attroff(A_BOLD);
	}

	fclose(fp);
	kill(pid, SIGKILL); /* It may have a lot more to say */
	while (waitpid(pid, NULL, 0) == -1 && errno == EINTR)
		;
	return n > 0;
}

/* Size, what file(1) makes of it and a hex dump, on as many rows as there are */
static void preview_binary(const char *fpath, off_t size, int width, int rows)
{
	int row = 1;

	mvprintw(row++, PREVIEW_COL, "[binary %s]", coolsize(size));
	if (get_output("file", "-b", (char *)fpath, -1, FALSE)) {
		g_buf[strcspn(g_buf, "\n")] = '\0';
		row = preview_wrap(row, g_buf, width);
	}

	FILE *fp = fopen(fpath, "r");

	if (!fp)
		return;

	unsigned char buf[16];
	int n = width >= 71 ? 16 : 8, got; /* A row takes 7 + 4 * n columns */

	++row; /* A blank line above the dump */
	for (unsigned off = 0; row <= rows && (got = fread(buf, 1, n, fp)); off += got, ++row) {
		mvprintw(row, PREVIEW_COL, "%04x", off);
		for (int i = 0; i < got; ++i) {
			move(row, PREVIEW_COL + 6 + (3 * i));
			printw("%02x", buf[i]);
			mvaddch(row, PREVIEW_COL + 7 + (3 * n) + i,
				buf[i] >= ' ' && buf[i] < 127 ? buf[i] : '.');
		}
	}
	fclose(fp);
}

#define PREVIEW_MAX_ENTS 1024 /* Folder entries sorted for the preview */

struct pent {
	bool dir, img, thumb;
	char name[NAME_MAX + 1];
};

/* Folders first, then the listing's name order */
static int pentcmp(const void *va, const void *vb)
{
	const struct pent *pa = va, *pb = vb;

	return pa->dir != pb->dir ? pb->dir - pa->dir : namecmpfn(pa->name, pb->name);
}

/* A name centred in a thumbnail cell, cut to its width */
static void thumb_name(int y, int x, const char *name, int width)
{
#ifndef NOLC
	wchar_t *w = unescape(name, width);
	int cols = wcswidth(w, wcslen(w));

	mvaddwstr(y, x + (MAX(width - cols, 0) / 2), w);
#else
	char *c = unescape(name, width + 1);

	mvaddstr(y, x + (width - (int)xstrlen(c)) / 2, c);
#endif
}

/* TRUE if the thumbnails moved by dir rows */
static bool thumb_scroll(int dir)
{
	if (thumbskip + dir < 0 || thumbskip + dir > thumbmax)
		return FALSE;
	thumbskip += dir;
	return TRUE;
}

static void thumbs_reset(void)
{
	for (int i = 0; i < thumbs.n; ++i)
		free(thumbs.path[i]);
	free(thumbs.path);
	thumbs.path = NULL;
	thumbs.n = thumbs.nconv = 0;
}

/* TRUE for a book whose cover nnn draws itself (NNN_IMAGEIO), a file or a folder */
static bool thumb_book(const char *name)
{
#ifdef __APPLE__
	return HAS_EXT(name, epubexts) && kitty_enabled();
#else
	(void)name;
	return FALSE;
#endif
}

/*
 * Queue a grid of the folder's first images if they are at least a quarter of its
 * entries, leaving up to half the pane to list the rest. Returns the rows used.
 * *past is set to the number of images scrolled past.
 */
static int preview_thumbs(const char *dpath, struct pent *ents, int count, int total, int rows, int *past)
{
	const char *env = getenv("NNN_THUMBS");
	int n = 0, width = PREVIEW_WIDTH;

	if ((env && !strcmp(env, "0")) || !isatty(STDOUT_FILENO))
		return 0;

	for (int i = 0; i < count; ++i)
		n += ents[i].img;
	if (!n || n * 4 < total)
		return 0;

	int maxcols = MAX(1, (width + 1) / (THUMB_WIDTH + 1));
	/* The other files, on up to half the pane */
	int list = MIN(total - n, rows / 2);
	bool over = n > maxcols * MAX(1, (rows - list - (list > 0)) / (THUMB_HEIGHT + 1));

	/* A blank line above them, and "+N files" if not all images fit */
	int room = rows - list - (list > 0 || over) - over;

	if (room < 4)
		return 0;

	int maxbands = MAX(1, room / (THUMB_HEIGHT + 1));
	int shown = MIN(n, maxcols * maxbands);

	/* The columns that make them largest, for 3:2 images (w = 3 * h) */
	int cols = 0, best = 0;

	for (int c = 1, b; c <= maxcols; ++c) {
		int size = MIN(((width + 1) / c) - 1, ((room / (b = (shown + c - 1) / c)) - 1) * 3);

		if (b <= maxbands && size > best) {
			best = size;
			cols = c;
		}
	}
	if (!cols)
		return 0;

	/* No taller than such an image needs, to keep each name under its image */
	int w = ((width + 1) / cols) - 1, h = MIN((room / ((shown + cols - 1) / cols)) - 1, (w + 2) / 3);
	/* Of what and where the grid is, to find it in the cache */
	unsigned long long hash = ((((((PREVIEW_COL * 31ULL) + cols) * 31) + w) * 31) + h);
	/* The old image can only stay up if the new one has its names where it had them */
	bool keep = thumbs.onscreen && thumbs.cols == cols && thumbs.w == w && thumbs.h == h
		    && imgcol == PREVIEW_COL + 1 && imgw == width;

	thumbmax = (n - shown + cols - 1) / cols;
	thumbskip = MIN(thumbskip, thumbmax);

	thumbs.cols = cols;
	thumbs.w = w;
	thumbs.h = h;
	thumbs.path = malloc(shown * sizeof(*thumbs.path));
	for (int i = 0; thumbs.path && i < count && thumbs.n < shown; ++i) {
		if (!ents[i].img)
			continue;

		if (*past < thumbskip * cols) { /* Not listed either */
			++*past;
			ents[i].thumb = TRUE;
			continue;
		}

		char path[PATH_MAX];
		struct stat sb;

		mkpath(dpath, ents[i].name, path);

		bool conv = *img_kind(path) != 'i';

		if (!(thumbs.path[thumbs.n] = strdup(path)))
			continue;
		thumbs.nconv += conv;
		ents[i].thumb = TRUE;
		if (!stat(path, &sb))
			hash = (hash * 31) + sb.st_mtime + sb.st_size;
		for (const char *c = path; *c; ++c)
			hash = (hash * 31) + (uchar_t)*c;

		attron(A_DIM);
		thumb_name(1 + (thumbs.n / cols * (h + 1)) + h,
			   PREVIEW_COL + (thumbs.n % cols * (w + 1)), ents[i].name, w);
		attroff(A_DIM);
		++thumbs.n;
	}

	if (!thumbs.n)
		return 0;

	int bands = (thumbs.n + cols - 1) / cols;

	if (!keep || imgh != bands * (h + 1))
		img_clear();
	xstrsncpy(imgpath, dpath, PATH_MAX);
	imgmtime = 0;
	imgbytes = (off_t)hash;
	imgcol = PREVIEW_COL + 1;
	imgw = width;
	imgh = bands * (h + 1);
	imgpending = TRUE;
	return imgh;
}

/*
 * Draw the preview pane for the currently hovered file
 * If the plugin .npreview is found, it is used.
 * Otherwise, the built-in previewer is used.
 */
static void preview_pane(const char *path)
{
	if (!ndents || !cfg.preview)
		return;

	int previewcol = PREVIEW_BORDER_COL;
	int previewwidth = PREVIEW_WIDTH;

	if (!PREVIEW_FITS)
		return;

	thumbs_reset(); /* redraw() cancelled the grid, if any; preview_thumbs() queues it again */

	/* Draw vertical border */
	for (int i = 0; i < xlines - 1; ++i) {
		move(i, previewcol);
		addch(ACS_VLINE | A_DIM);
	}

	char fpath[PATH_MAX];
	mkpath(path, pdents[cur].name, fpath);

	static char scrolled[PATH_MAX];

	if (strcmp(fpath, scrolled)) { /* Another entry starts at its top */
		xstrsncpy(scrolled, fpath, PATH_MAX);
		thumbskip = 0;
	}

	/* The .npreview plugin, if any, goes first; no output from it means the built-in preview */
	if (!previewer) {
		previewer = malloc(PATH_MAX); /* mkpath() needs PATH_MAX and adds a '/' */
		if (previewer)
			mkpath(plgpath, utils[UTIL_NPREVIEW], previewer);
	}

	if (previewer && !access(previewer, X_OK)) {
		char widthbuf[16], heightbuf[16];
		snprintf(widthbuf, sizeof(widthbuf), "%d", previewwidth);
		snprintf(heightbuf, sizeof(heightbuf), "%d", xlines - 2);

		char *argv[] = {previewer, fpath, widthbuf, heightbuf, NULL};
		pid_t pid;
		FILE *fp = spawn_read(argv, &pid);

		if (fp) {
			bool drew = preview_lines(fp, previewwidth);

			fclose(fp);
			waitpid(pid, NULL, 0);
			if (drew)
				return;
		}
	}

	struct stat isb;

	if (is_image(fpath) && !stat(fpath, &isb)
	    && (S_ISREG(isb.st_mode) || (S_ISDIR(isb.st_mode) && thumb_book(fpath)))) {
		xstrsncpy(imgpath, fpath, PATH_MAX);
		imgmtime = isb.st_mtime;
		imgbytes = isb.st_size;
		/* The old image can only stay up if the new one covers it */
		if (imgcol != PREVIEW_COL + 1 || imgw != previewwidth || imgh != xlines - 3)
			img_clear();
		imgcol = PREVIEW_COL + 1;
		imgw = previewwidth;
		imgh = xlines - 3;
		imgpending = TRUE;
		return;
	}

	struct stat sb;
	if (lstat(fpath, &sb) == -1)
		return;

	/* For directories, list folders first, then files, in the listing's name order */
	if (S_ISDIR(sb.st_mode)) {
		DIR *dirp = opendir(fpath);
		if (!dirp)
			return;

		struct pent *ents = malloc(PREVIEW_MAX_ENTS * sizeof(*ents));
		int count = 0, over = 0, maxlines = xlines - 3; /* Rows 1 to xlines - 3 */
		struct dirent *dp;
		struct stat esb;

		while (ents && (dp = readdir(dirp))) {
			const char *name = dp->d_name;

			if (name[0] == '.' && (!cfg.showhidden || !name[1] || (name[1] == '.' && !name[2])))
				continue;

			if (count == PREVIEW_MAX_ENTS) { /* Not sorted, only counted */
				++over;
				continue;
			}

			bool dir = dp->d_type == DT_DIR;

			if (dp->d_type == DT_LNK || dp->d_type == DT_UNKNOWN)
				dir = !fstatat(dirfd(dirp), name, &esb, 0) && S_ISDIR(esb.st_mode);
			ents[count].dir = dir;
			/* Apple Books keeps an unpacked epub as a folder */
			ents[count].img = dir ? thumb_book(name)
					      : (dp->d_type == DT_REG || dp->d_type == DT_LNK)
						&& (is_thumb(name) || thumb_book(name));
			ents[count].thumb = FALSE;
			xstrsncpy(ents[count++].name, name, sizeof(ents->name));
		}
		closedir(dirp);

		if (ents) {
			qsort(ents, count, sizeof(*ents), pentcmp);
			int total = count + over;
			int past = 0, top = preview_thumbs(fpath, ents, count, total, maxlines, &past);
			int first = top ? top + 1 : 0; /* A blank line below a grid */
			int lines = maxlines - first, left = total - thumbs.n - past;
			int shown = left > lines && (top || lines > 1) ? lines - 1 : lines;
			int row = 0;

			for (int i = 0; i < count && row < shown; ++i) {
				if (ents[i].thumb)
					continue;

				int attrs = (ents[i].dir ? A_BOLD : 0);

				if (ents[i].name[0] == '.')
					attrs |= A_ITALIC | A_DIM;

				attron(attrs);
				mvprintw(1 + first + row++, PREVIEW_COL, "%.*s%s",
					 previewwidth - ents[i].dir, ents[i].name, ents[i].dir ? "/" : "");
				attroff(attrs);
			}
			if (left > row && first + row < maxlines) { /* Below a grid not dim */
				attron(top ? 0 : A_DIM);
				mvprintw(1 + first + row, PREVIEW_COL, "+%d %s", left - row,
					 !top ? "more" : left - row == 1 ? "file" : "files");
				attroff(A_DIM);
			}
			free(ents);
		}
		return;
	}

	/* For symlinks, resolve and show target */
	if (S_ISLNK(sb.st_mode)) {
		char target[PATH_MAX];
		ssize_t len = readlink(fpath, target, sizeof(target) - 1);
		if (len > 0) {
			target[len] = '\0';
			mvprintw(1, PREVIEW_COL, "-> %.*s", previewwidth - 3, target);
		}
		/* Resolve symlink for further preview */
		if (stat(fpath, &sb) == -1)
			return;
	}

	/* For regular files, show content preview if text */
	if (S_ISREG(sb.st_mode)) {
		if (sb.st_size == 0) {
			mvaddstr(1, PREVIEW_COL, "[empty file]");
			return;
		}

		if (!is_text_file(fpath)) {
			if (!preview_archive(fpath, previewwidth, xlines - 3))
				preview_binary(fpath, sb.st_size, previewwidth, xlines - 3);
			return;
		}

		FILE *fp = fopen(fpath, "r");

		if (fp) {
			preview_lines(fp, previewwidth);
			fclose(fp);
		}
	}
}

static bool detailauto; /* Detail view was switched off for a narrow screen; restore it when the screen widens */

static int adjust_cols(int n)
{
	const int total = n;

	/* Calculate the number of cols available to print entry name */
#ifdef ICONS_ENABLED
	n -= (g_state.oldcolor ? 0 : ICON_SIZE + ICON_PADDING_LEFT_LEN + ICON_PADDING_RIGHT_LEN);
#endif
	/* Leading space, time, permissions, size and the space before the git status */
	int detailcols = 1 + markcols() + iconcols() + time_cols() + capcols()
			 + (cfg.noperms ? 0 : COL_GAP + PERM_COLS)
			 + (sizecols ? COL_GAP + sizecols : 0)
			 + (git_statuses.show ? 1 : 0);
	int need = detailcols + (git_statuses.show ? 6 : 4);

	if (detailauto && !cfg.showdetail && n >= need) {
		cfg.showdetail = 1;
		detailauto = FALSE;
	}

	if (cfg.showdetail) {
		/* Fallback to light mode if the name column would be too narrow */
		if (n < need) {
			cfg.showdetail = 0;
			detailauto = TRUE;
		} else /* 2 more accounted for below */
			n -= detailcols + (git_statuses.show ? 2 : 0);
	} else if (cfg.normalgit && git_statuses.show)
		n -= 3;

	/* 2 columns for preceding space and indicator, 1 more for the trailing cap */
	n -= 2 + (pills_on() ? 1 : 0);
	namepad = total - n;
	return n;
}

static void draw_line(int ncols)
{
	ncols = adjust_cols(ncols);

	/* The rows are blanked and flushed before they are drawn: hide that, or they flicker */
	term_write(SYNC_BEGIN);

	move(2 + last - curscroll, 0);
	macos_icons_hack();
	printent(last, ncols, FALSE);

	move(2 + cur - curscroll, 0);
	macos_icons_hack();
	printent(cur, ncols, TRUE);

	if (g_state.oldcolor)
		attroff(COLOR_PAIR(cfg.curctx + 1) | A_BOLD);

	markhovered();
	refresh();
	term_write(SYNC_END);
}

static bool sshid_done;

/* "user@host" (short host, as zsh %n@%m) when running over ssh */
static void sshid_init(void)
{
	char host[_POSIX_HOST_NAME_MAX + 1];
	const char *user;
	struct passwd *pw;

	if (xgetenv("NNN_SSHID", "1")[0] == '0' || !(getenv("SSH_CONNECTION") || getenv("SSH_TTY")))
		return;

	pw = getpwuid(geteuid());
	user = pw ? pw->pw_name : getenv("USER");
	if (!user || gethostname(host, sizeof(host)) < 0)
		return;

	host[sizeof(host) - 1] = '\0';
	host[strcspn(host, ".")] = '\0';
	#ifdef NERD
	snprintf(sshid, sizeof(sshid), "\xee\xa2\xb1 %.64s@%.255s", user, host); /* U+E8B1, the zsh-prompt ssh glyph */
#else
	snprintf(sshid, sizeof(sshid), "%.64s@%.255s", user, host);
#endif
}

/*
 * Give the listing what its longest name needs, and the preview 25 to 80% of
 * the rest; split evenly if a name is wider than the screen or NNN_SPLITFIT=0
 */
static void set_splitcol(int ncols)
{
	const char *fit = getenv("NNN_SPLITFIT");

	splitcol = xcols / 2;
	if (fit && !strcmp(fit, "0"))
		return;

	set_fitcols();
	adjust_cols(ncols); /* Counts namepad */

	int want = list_width(0, ndents);

	if (want < xcols)
		splitcol = MIN(MAX(want, xcols / 5), MIN(xcols * 3 / 4, xcols - 3 - MIN_PREVIEW_COLS));
}

static void redraw(char *path)
{
	getmaxyx(stdscr, xlines, xcols);

	int ncols = (xcols <= PATH_MAX) ? xcols : PATH_MAX;
	img_cancel(); /* preview_pane() queues it again */
	thumbmax = 0; /* and preview_thumbs() sets it */
	if (!cfg.preview)
		img_forget();

	int i, j = 1;

	// Fast redraw
	if (g_state.move) {
		g_state.move = 0;

		if (ndents && (last_curscroll == curscroll)
		    && !cfg.preview)
			return draw_line(ncols);
	}

	DPRINTF_S(__func__);

	/* Clear screen */
	erase();

	/* Enforce scroll/cursor invariants */
	move_cursor(cur, 1);

	/* Limit listing width when preview pane is active */
	if (cfg.preview && PREVIEW_FITS) {
		set_splitcol(ncols);
		if (ncols > splitcol)
			ncols = splitcol;
	}

	/* Fail redraw on a screen too narrow for the top line */
	if (ncols <= MIN_DISPLAY_COL) {
		printmsg(messages[MSG_FEW_COLUMNS]);
		return;
	}

	//DPRINTF_D(cur);
	DPRINTF_S(path);

	/* The current context and the path are pills (2 more columns each) when caps are available */
	bool ctxpill = pills_on();
	/* Only the contexts in use are listed, each a pill or a number and a space */
	int mincol = ctxpill ? 2 : 0; /* Caps of the path pill */

	for (i = 0; i < CTX_MAX; ++i)
		if (g_ctx[i].c_cfg.ctxactive)
			mincol += ctxpill ? 4 : 2;
	int brcols = 0;
	int sshcols = 0;

	if (!sshid_done) {
		sshid_done = TRUE;
		sshid_init();
	}
	if (sshid[0]) {
		sshcols = 1; /* the space before the path */
		for (char *c = sshid; *c; ++c) /* display columns: skip UTF-8 continuation bytes */
			sshcols += ((*c & 0xC0) != 0x80);
		if (mincol + sshcols + 10 > ncols)
			sshcols = 0;
		else
			mincol += sshcols;
	}
	/* Own pill: its two caps replace the path's opening cap, so one more column */
	bool sshpill = sshcols && sshpairs && ctxpill;

	if (sshpill)
		++mincol;

	/* Git segment as in zsh-prompt: cap into it, " <git><branch>  <summary> ", closing cap; only if the path still has room */
	if (ctxpill && gitbranch[0]) {
		brcols = 8 + (cfg.gitonly ? GITONLY_COLS : 0);
		for (char *c = gitbranch; *c; ++c) /* display columns: skip UTF-8 continuation bytes */
			brcols += ((*c & 0xC0) != 0x80);
		if (mincol + brcols + 10 > ncols)
			brcols = 0;
		else
			mincol += brcols;
	}
	/* Without the git segment the mark follows the path */
	bool onlymark = cfg.gitonly && !brcols && (mincol + GITONLY_COLS + 10 <= ncols);

	if (onlymark)
		mincol += GITONLY_COLS;

	for (i = 0; i < CTX_MAX; ++i) {
		ctxend[i] = 0;
		if (!g_ctx[i].c_cfg.ctxactive)
			continue;

		if (ctxpill) { /* Current: context colour; others: grey */
			int pair = (cfg.curctx == i) ? i + 1 : C_CTX;

			pill_open_pair(pair);
			addch(i + '1');
			pill_close_pair(pair);
		} else {
			addch((i + '1') | ((cfg.curctx != i) ? 0 : (COLOR_PAIR(i + 1) | A_REVERSE)));
			addch(' ');
		}
		ctxend[i] = getcury(stdscr) ? ncols : getcurx(stdscr); /* May wrap if narrow */
	}

	if (sshpill) {
		short cf, cb;

		attron(COLOR_PAIR(C_SSH + 2));
		addstr(PILL_L);
		attroff(COLOR_PAIR(C_SSH + 2));
		attron(COLOR_PAIR(C_SSH));
		addstr(sshid);
		attroff(COLOR_PAIR(C_SSH));
		/* seamless: purple on the path colour */
		pair_content(cfg.curctx + 1, &cf, &cb);
		pair_init(C_SSH + 1, sshbg, cf);
		attron(COLOR_PAIR(C_SSH + 1));
		addstr(PILL_R);
		attroff(COLOR_PAIR(C_SSH + 1));
	}

	attron(COLOR_PAIR(cfg.curctx + 1));
	if (ctxpill && !sshpill)
		addstr(PILL_L);
	attron(ctxpill ? A_REVERSE : A_UNDERLINE);

	if (sshcols) {
		if (!sshpill)
			addstr(sshid);
		addch(' ');
	}

	/* Print path */
	bool in_home = set_tilde_in_path(path);
	char *ptr = in_home ? &path[homelen - 1] : path;

	i = (int)xstrlen(ptr);
	if ((i + mincol) <= ncols)
		addnstr(ptr, ncols - mincol);
	else {
		char *base = xmemrchr((uchar_t *)ptr, '/', i);

		if (in_home) {
			addch(*ptr);
			++ptr;
			i = 1;
		} else
			i = 0;

		if (ptr && (base != ptr)) {
			while (ptr < base) {
				if (*ptr == '/') {
					i += 2; /* 2 characters added */
					if (ncols < i + mincol) {
						base = NULL; /* Can't print more characters */
						break;
					}

					addch(*ptr);
					addch(*(++ptr));
				}
				++ptr;
			}
		}

		if (base)
			addnstr(base, ncols - (mincol + i));
	}

	if (in_home)
		reset_tilde_in_path(path);

	if (onlymark)
		addstr(GITONLY_MARK);

	attroff(A_REVERSE | A_UNDERLINE);
	if (brcols) {
		/* Changes: a " +", " ~" or " ?" entry in the summary (same test as zsh-prompt) */
		int k = (strstr(gitbranch, " +") || strstr(gitbranch, " ~") || strstr(gitbranch, " ?")) ? 1 : 0;
		short cf, cb;

		pair_content(cfg.curctx + 1, &cf, &cb);
		pair_init(C_GIT + (3 * k), cf, gitrgb ? 233 + k : (k ? 160 : 28));
		attroff(COLOR_PAIR(cfg.curctx + 1));
		attron(COLOR_PAIR(C_GIT + (3 * k)));
		addstr(PILL_R); /* seamless: path colour on the segment colour */
		attroff(COLOR_PAIR(C_GIT + (3 * k)));
		attron(COLOR_PAIR(C_GIT + (3 * k) + 1));
		addstr(gittrack ? " \xee\x97\xbb" : " \xee\x99\x9d"); /* U+E5FB dotfiles / U+E65D git */
		addstr(" \xee\x9c\xa5  "); /* U+E725 branch */
		addstr(gitbranch);
		if (cfg.gitonly)
			addstr(GITONLY_MARK);
		attroff(COLOR_PAIR(C_GIT + (3 * k) + 1));
		attron(COLOR_PAIR(C_GIT + (3 * k) + 2));
		addstr(PILL_R);
		attroff(COLOR_PAIR(C_GIT + (3 * k) + 2));
	} else if (ctxpill)
		addstr(PILL_R);
	attroff(COLOR_PAIR(cfg.curctx + 1));

	/* Go to first entry */
	if (curscroll > 0) {
		move(1, 0);
#ifdef ICONS_ENABLED
		addstr(ICON_ARROW_UP);
#else
		addch('^');
#endif
	}

	int onscreen = MIN(ONSCREEN + curscroll, ndents);
	int len = scanselforpath(path, FALSE);

	set_fitcols();
	ncols = adjust_cols(ncols);

	/* Print listing */
	for (i = curscroll; i < onscreen; ++i) {
		move(++j, 0);

		if (len)
			findmarkentry(len, &pdents[i]);

		printent(i, ncols, i == cur);
	}

	if (g_state.oldcolor)
		attroff(COLOR_PAIR(cfg.curctx + 1) | A_BOLD);

	/* Go to last entry */
	if (onscreen < ndents) {
		move(xlines - 2, 0);
#ifdef ICONS_ENABLED
		addstr(ICON_ARROW_DOWN);
#else
		addch('v');
#endif
	}

	markhovered();

	if (cfg.preview)
		preview_pane(path);

	if (!imgpending)
		img_clear(); /* No image to replace the one on screen */
}

#define FIND_MAX   (1 << 19) /* Entries listed by one search */
#define FIND_BLOCK (1 << 20) /* Bytes of one block of names */
#define FIND_ROWS  MAX(xlines - 3, 1)

struct finder {
	char **ents, *block; /* Paths below the current directory, folders ending in '/' */
	int *hits, n, nhits, cap, next; /* next: the entry to look at for a folder to read */
	size_t used;
	bool capped, nomatch; /* nomatch: the regex is not valid yet */
};

/* A block starts with a pointer to the one before it */
static char *find_store(struct finder *f, size_t len)
{
	if (!f->block || f->used + len > FIND_BLOCK) {
		char *block = malloc(FIND_BLOCK);

		if (!block)
			return NULL;
		memcpy(block, &f->block, sizeof(char *));
		f->block = block;
		f->used = sizeof(char *);
	}

	f->used += len;
	return f->block + f->used - len;
}

static bool find_isdir(const char *path)
{
	return path[xstrlen(path) - 1] == '/';
}

/* The name is matched, like the filter does, or the whole path for a query with a '/' */
static bool find_match(const fltrexp_t *fltr, const char *path)
{
	if (!fltr->str[0])
		return TRUE;
	if (strchr(fltr->str, '/'))
		return filterfn(fltr, path);

	if (!find_isdir(path))
		return filterfn(fltr, xbasename((char *)path));

	char name[PATH_MAX]; /* Without the '/', so a regex can anchor the end */

	xstrsncpy(name, path, xstrlen(path)); /* One short, dropping the '/' */
	return filterfn(fltr, xbasename(name));
}

/* Lists one folder ("" is the current one), without a stat per entry where d_type tells */
static void find_read(struct finder *f, const char *dir, const fltrexp_t *fltr)
{
	int fd = open(*dir ? dir : ".", O_RDONLY | O_DIRECTORY | (*dir ? O_NOFOLLOW : 0));
	DIR *dirp = fd < 0 ? NULL : fdopendir(fd);
	struct dirent *dp;
	size_t dlen = xstrlen(dir);

	if (!dirp) {
		if (fd >= 0)
			close(fd);
		return;
	}

	while ((dp = readdir(dirp))) {
		const char *name = dp->d_name;
		bool isdir = FALSE;
		struct stat sb;

		if (name[0] == '.' && (!cfg.showhidden || selforparent(name)))
			continue;

		bool known = FALSE;

#ifdef DT_DIR
		known = dp->d_type != DT_UNKNOWN;
		isdir = dp->d_type == DT_DIR;
#endif
		if (!known && !fstatat(fd, name, &sb, AT_SYMLINK_NOFOLLOW))
			isdir = S_ISDIR(sb.st_mode);

		size_t nlen = xstrlen(name), len = dlen + nlen + isdir + 1;

		if (len > PATH_MAX)
			continue;

		char *path = (f->n < FIND_MAX) ? find_store(f, len) : NULL;

		if (path && f->n == f->cap) {
			int cap = f->cap ? f->cap << 1 : 1024;
			char **ents = realloc(f->ents, cap * sizeof(*ents));

			if (ents)
				f->ents = ents;

			int *hits = ents ? realloc(f->hits, cap * sizeof(*hits)) : NULL;

			if (hits) {
				f->hits = hits;
				f->cap = cap;
			} else
				path = NULL;
		}

		if (!path) {
			f->capped = TRUE;
			break;
		}

		memcpy(path, dir, dlen);
		memcpy(path + dlen, name, nlen);
		if (isdir)
			path[dlen + nlen] = '/';
		path[len - 1] = '\0';

		f->ents[f->n] = path;
		if (!f->nomatch && find_match(fltr, path))
			f->hits[f->nhits++] = f->n;
		++f->n;
	}

	closedir(dirp);
}

/* TRUE while there are folders left to read */
static bool find_pending(struct finder *f)
{
	while (f->next < f->n && !find_isdir(f->ents[f->next]))
		++f->next;

	return !f->capped && f->next < f->n;
}

static uint64_t find_msec(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ((uint64_t)ts.tv_sec * 1000) + (ts.tv_nsec / 1000000);
}

/* The current filter mode applied to the query; the regex is kept for the folders read later */
struct find_filter {
	fltrexp_t fltr;
#ifdef PCRE2
	pcre2_code *re;
#else
	regex_t re;
#endif
	bool compiled;
};

static void find_free_regex(struct find_filter *ff)
{
	if (!ff->compiled)
		return;
#ifdef PCRE2
	pcre2_code_free(ff->re);
#else
	regfree(&ff->re);
#endif
	ff->compiled = FALSE;
}

/* Matches everything read so far against a changed query */
static void find_filter_set(struct finder *f, struct find_filter *ff, const char *query)
{
	find_free_regex(ff);
	f->nomatch = FALSE;
	f->nhits = 0;
	ff->fltr.str = query;

	if (cfg.regex && query[0]) {
		if (setfilter(&ff->re, query)) {
			f->nomatch = TRUE;
			return;
		}
		ff->compiled = TRUE;
#ifdef PCRE2
		ff->fltr.pcre2x = ff->re;
#else
		ff->fltr.regex = &ff->re;
#endif
	}

	for (int i = 0; i < f->n; ++i)
		if (find_match(&ff->fltr, f->ents[i]))
			f->hits[f->nhits++] = i;
}

/* Applies an editing key to the query, TRUE if it changed */
static bool find_edit(char *query, size_t size, wint_t c)
{
	size_t len = xstrlen(query);

	if (c == CONTROL('U')) {
		query[0] = '\0';
		return len != 0;
	}

	if (c == '\b' || c == DEL || c == KEY_BACKSPACE || c == KEY_DC) {
		if (!len)
			return FALSE;
		while (--len && (query[len] & 0xc0) == 0x80) /* The whole of a multibyte character */
			;
		query[len] = '\0';
		return TRUE;
	}

	char mb[MB_LEN_MAX];
	int n = (c >= ' ') ? wctomb(mb, (wchar_t)c) : 0;

	if (n <= 0 || len + n >= size)
		return FALSE;
	memcpy(query + len, mb, n);
	query[len + n] = '\0';
	return TRUE;
}

/* A path too wide for the row loses its start, which keeps the name in view */
static void find_row(int row, const char *path, int width)
{
	int over = -width;

	for (const char *p = path; *p; ++p)
		over += (*p & 0xc0) != 0x80;

	move(row, 1);
	if (over > 0) {
		addstr("...");
		for (over += 3; over > 0 && *path; --over)
			while ((*++path & 0xc0) == 0x80)
				;
		width -= 3;
	}
#ifndef NOLC
	addwstr(unescape(path, width));
#else
	addstr(unescape(path, width + 1));
#endif
}

static void find_draw(const struct finder *f, const char *query, int sel, int top, bool walking)
{
	char info[64];

	erase();
	for (int i = 0; i < FIND_ROWS && top + i < f->nhits; ++i) {
		const char *path = f->ents[f->hits[top + i]];
		attr_t attr = (find_isdir(path) ? A_BOLD : 0) | (top + i == sel ? A_REVERSE : 0);

		attron(attr);
		find_row(2 + i, path, MAX(xcols - 2, 4));
		attroff(attr);
	}

	snprintf(info, sizeof(info), "%d/%d%s%s", f->nhits, f->n, f->capped ? "+" : "", walking ? " ..." : "");
	printmsg(info);

	attron_curctx();
	mvaddstr(0, 1, "find: ");
	attroff_curctx();
	addstr(query);
	refresh();
}

/*
 * Searches below the current directory, one level after another, matching the names as they are
 * read. Keys are served between folders. TRUE if an entry was picked, its relative path in out.
 */
static bool find_below(const char *seed, char *out)
{
	struct finder f = {0};
	char query[NAME_MAX + 1];
	int sel = 0, top = 0, r;
	bool walking, dirty = TRUE, refilter, picked = FALSE;
	uint64_t drawn = 0;
	wint_t c;
	struct find_filter ff = { .fltr = { .str = "" } };

	xstrsncpy(query, seed, sizeof(query));

	img_clear();
	cleartimeout();
	curs_set(TRUE);
	find_read(&f, "", &ff.fltr);
	refilter = query[0] != '\0';

	for (;;) {
		if (g_state.interrupt) /* ^C */
			break;

		if (refilter) {
			find_filter_set(&f, &ff, query);
			sel = top = 0;
			refilter = FALSE;
			dirty = TRUE;
		}

		walking = find_pending(&f);
		if (dirty && (!walking || find_msec() - drawn >= 100)) {
			sel = MAX(MIN(sel, f.nhits - 1), 0);
			top = MIN(MAX(top, sel - FIND_ROWS + 1), sel);
			find_draw(&f, query, sel, top, walking);
			drawn = find_msec();
			dirty = FALSE;
		}

		timeout(walking ? 0 : -1);
		r = get_wch(&c);
		if (r == ERR) {
			if (!walking)
				break;
			/* A short stretch of reading, then look for keys again */
			for (uint64_t end = find_msec() + 20; find_pending(&f) && find_msec() < end;)
				find_read(&f, f.ents[f.next++], &ff.fltr);
			dirty = TRUE;
			continue;
		}

		dirty = TRUE;
		drawn = 0;

		if (c == ESC || c == CONTROL('K') || c == CONTROL('Q'))
			break;
		if (c == '\r' || c == '\n' || (r == KEY_CODE_YES && c == KEY_ENTER)) {
			if (!f.nhits)
				continue;

			size_t len = xstrsncpy(out, f.ents[f.hits[MIN(sel, f.nhits - 1)]], PATH_MAX) - 1;

			if (out[len - 1] == '/')
				out[len - 1] = '\0';
			picked = TRUE;
			break;
		}

		bool fnkey = (r == KEY_CODE_YES); /* Its codes overlap characters */

		/* The draw keeps sel in range */
		if ((fnkey && c == KEY_UP) || c == CONTROL('P'))
			--sel;
		else if ((fnkey && c == KEY_DOWN) || c == CONTROL('N'))
			++sel;
		else if (fnkey && c == KEY_PPAGE)
			sel -= FIND_ROWS;
		else if (fnkey && c == KEY_NPAGE)
			sel += FIND_ROWS;
#ifdef KEY_RESIZE
		else if (fnkey && c == KEY_RESIZE)
			handle_key_resize();
#endif
		else if (!fnkey || c == KEY_BACKSPACE || c == KEY_DC)
			refilter = find_edit(query, sizeof(query), c);
	}

	g_state.interrupt = 0; /* Else the next listing drops du mode */
	find_free_regex(&ff);
	while (f.block) {
		char *prev;

		memcpy(&prev, f.block, sizeof(char *));
		free(f.block);
		f.block = prev;
	}
	free(f.ents);
	free(f.hits);
	curs_set(FALSE);
	settimeout();
	return picked;
}

static bool cdprep(char *lastdir, char *lastname, char *path, char *newpath)
{
	if (lastname)
		lastname[0] =  '\0';

	/* Save last working directory */
	xstrsncpy(lastdir, path, PATH_MAX);

	/* Save the newly opted dir in path */
	xstrsncpy(path, newpath, PATH_MAX);
	DPRINTF_S(path);

	clearfilter();
	return cfg.filtermode;
}

static void showselsize(const char *path)
{
	off_t sz = 0;
	int len = scanselforpath(path, FALSE);

	for (int r = 0, selcount = nselected; (r < ndents) && selcount; ++r)
		if (findinsel(findselpos, len + xstrsncpy(g_sel + len, pdents[r].name, pdents[r].nlen))) {
			sz += cfg.blkorder ? pdents[r].blocks : pdents[r].size;
			--selcount;
		}

	printmsg(coolsize(cfg.blkorder ? sz << blk_shift : sz));
}

/* Top line pill text, the same summary as the zsh prompt ("branch +s ~u !c ?n ↑a ↓b"), from the
 * dotfiles function (which picks ~/.dotfiles for tracked folders); without it there is no segment.
 * NNN_GITBRANCH=0 disables. No shell string is built: argv only, paths are never interpolated. */
static bool gitbranch_on = TRUE;

static void git_branch_update(const char *path)
{
	char df[PATH_MAX];
	int fd[2];

	(void)path;
	gitbranch[0] = '\0';
	gittrack = FALSE;
	/* The top line segment follows the status column: -G / i turn both on and off */
	if (!cfg.normalgit || !gitbranch_on || !gitpairs || !pills_on() || !home)
		return;

	snprintf(df, sizeof df, "%s/.local/share/zsh/site-functions/dotfiles/dotfiles", home);
	if (access(df, R_OK) != 0)
		return;

	if (pipe(fd) < 0)
		return;

	pid_t pid = fork();

	if (pid < 0) {
		close(fd[0]);
		close(fd[1]);
		return;
	}

	if (pid == 0) {
		dup2(fd[1], STDOUT_FILENO);
		if (devnullfd >= 0) {
			dup2(devnullfd, STDIN_FILENO);
			dup2(devnullfd, STDERR_FILENO);
		}
		close(fd[0]);
		close(fd[1]);
		execlp("zsh", "zsh", "-f", "-c", "source \"$1\" --print-status", "zsh", df, (char *)NULL);
		_exit(127);
	}

	close(fd[1]);

	FILE *fp = fdopen(fd[0], "r");
	char line[PATH_MAX + 64];

	if (!fp) {
		close(fd[0]);
		waitpid(pid, NULL, 0);
		return;
	}

	/* line 1: summary, line 2: tracked flag */
	if (fgets(gitbranch, sizeof gitbranch, fp)) {
		gitbranch[strcspn(gitbranch, "\n")] = '\0';
		gittrack = fgets(line, sizeof line, fp) && line[0] == '1';
	}

	fclose(fp);
	waitpid(pid, NULL, 0);
}

static bool init_browse_context(char *ipath, char **path, char **lastdir, char **lastname)
{
#ifndef NOSSN
	if (curssn[0] && load_session(curssn, path, lastdir, lastname, FALSE))
		return TRUE;
#endif
	g_ctx[0].c_last[0] = '\0';
	*lastdir = g_ctx[0].c_last;

	if (g_state.initfile) {
		xstrsncpy(g_ctx[0].c_name, xbasename(ipath), sizeof(g_ctx[0].c_name));
		xdirname(ipath);
	} else
		g_ctx[0].c_name[0] = '\0';

	*lastname = g_ctx[0].c_name;

	xstrsncpy(g_ctx[0].c_path, ipath, PATH_MAX);
	if (g_state.initfile) {
		free(initpath);
		initpath = ipath = getcwd(NULL, 0); // NOLINT
		if (!initpath)
			return FALSE;
	}
	*path = g_ctx[0].c_path;

	g_ctx[0].c_fltr[0] = g_ctx[0].c_fltr[1] = '\0';
	g_ctx[0].c_cfg = cfg;
	return TRUE;
}

static bool browse(char *ipath, int pkey)
{
	alignas(max_align_t) char newpath[PATH_MAX];
	alignas(max_align_t) char openfile[NAME_MAX + 1];
	char *path, *lastdir, *lastname, *dir, *tmp;
	pEntry pent;
	enum action sel;
	struct stat sb;
	int r = -1, presel, selstartid = 0, selendid = 0;
	const uchar_t opener_flags = (cfg.cliopener ? F_CLI : (F_NOTRACE | F_NOSTDIN | F_NOWAIT));
	bool watch = FALSE, cd = TRUE, bmpick = FALSE; /* bmpick: the filter prompt just opened in the bookmarks directory */
	ino_t inode = 0;

#ifndef NOMOUSE
	MEVENT event = {0};
	struct timespec mousetimings[2] = {{.tv_sec = 0, .tv_nsec = 0}, {.tv_sec = 0, .tv_nsec = 0}};
	int mousedent[2] = {-1, -1};
	bool currentmouse = 1, rightclicksel = 0;
#endif

	atexit(dentfree);

	getmaxyx(stdscr, xlines, xcols);

	if (!init_browse_context(ipath, &path, &lastdir, &lastname))
		return FALSE;

	newpath[0] = openfile[0] = '\0';

	presel = pkey ? ((pkey == CREATE_NEW_KEY) ? 'n' : ';') : (((cfg.filtermode
#ifndef NOSSN
			|| (curssn[0] && (g_ctx[cfg.curctx].c_fltr[0] == FILTER
				|| g_ctx[cfg.curctx].c_fltr[0] == RFILTER)
				&& g_ctx[cfg.curctx].c_fltr[1])
#endif
			) && !cfg.blkorder) ? FILTER : 0);

	pdents = xrealloc(pdents, total_dents * sizeof(struct entry));
	if (!pdents)
		errexit();

	/* Allocate buffer to hold names */
	pnamebuf = (char *)xrealloc(pnamebuf, NAMEBUF_INCR);
	if (!pnamebuf)
		errexit();

	/* The following call is added to handle a broken window at start */
	if (presel == FILTER)
		handle_key_resize();

begin:
	findtotal = 0; /* The entries are read again */
	/*
	 * Can fail when permissions change while browsing.
	 * It's assumed that path IS a directory when we are here.
	 */
	if (chdir(path) == -1) {
		DPRINTF_S("directory inaccessible");
		valid_parent(path, lastname);
		setdirwatch();
	}

#ifndef NOX11
	xterm_cfg(path);
#endif

	git_branch_update(path);

#ifdef LINUX_INOTIFY
	if ((presel == FILTER || watch) && inotify_wd >= 0) {
		inotify_rm_watch(inotify_fd, inotify_wd);
		inotify_wd = -1;
		watch = FALSE;
	}
#elif defined(BSD_KQUEUE)
	if ((presel == FILTER || watch) && event_fd >= 0) {
		close(event_fd);
		event_fd = -1;
		watch = FALSE;
	}
#elif defined(HAIKU_NM)
	if ((presel == FILTER || watch) && haiku_hnd != NULL) {
		haiku_stop_watch(haiku_hnd);
		haiku_nm_active = FALSE;
		watch = FALSE;
	}
#endif

	if (order && cd) {
		if (cfgsort[cfg.curctx] != '0') {
			if (cfgsort[cfg.curctx] == 'z') {
				set_sort_flags('c');
				cfg.timetype = cfg.prevtime;
			}
			if ((!cfgsort[cfg.curctx] || (cfgsort[cfg.curctx] == 'c'))
			    && ((r = get_kv_key(order, path, maxorder, NNN_ORDER)) > 0)) { // NOLINT
				cfg.prevtime = cfg.timetype;
				set_sort_flags(r);
				cfgsort[cfg.curctx] = 'z';
			}
		} else
			cfgsort[cfg.curctx] = cfgsort[CTX_MAX];
	}
	cd = TRUE;

	populate(path, lastname);
	if (g_state.interrupt) {
		g_state.interrupt = cfg.apparentsz = cfg.blkorder = 0;
		blk_shift = BLK_SHIFT_512;
		presel = CONTROL('L');
	}

#ifdef LINUX_INOTIFY
	if (presel != FILTER && inotify_wd == -1 && inotify_fd >= 0)
		inotify_wd = inotify_add_watch(inotify_fd, path, INOTIFY_MASK);
#elif defined(BSD_KQUEUE)
	if (presel != FILTER && event_fd == -1) {
#ifdef O_EVTONLY
		event_fd = open(path, O_EVTONLY);
#else
		event_fd = open(path, O_RDONLY);
#endif
		if (event_fd >= 0)
			EV_SET(&events_to_monitor[0], event_fd, EVFILT_VNODE,
			       EV_ADD | EV_CLEAR, KQUEUE_FFLAGS, 0, path);
	}
#elif defined(HAIKU_NM)
	haiku_nm_active = haiku_watch_dir(haiku_hnd, path) == EXIT_SUCCESS;
#endif

	while (1) {
		/* Do not do a double redraw in filterentries */
		if ((presel != FILTER) || !filterset()) {
			redraw(path);
			statusbar(path);
		}
		if (gitstat_notice) {
			printwait(gitstat_notice, &presel);
			gitstat_notice = NULL;
		}

#ifdef BENCH
		/* Lod and exit for performance profiling e.g. to run 'time nnn -T d /' */
		return EXIT_SUCCESS;
#endif

nochange:
		/* Exit if parent has exited */
		if (getppid() == 1)
			_exit(EXIT_FAILURE);

		/* If CWD is deleted or moved or perms changed, find an accessible parent */
		if (chdir(path) == -1)
			goto begin;

		/* If STDIN is no longer a tty (closed) we should exit */
		if (!isatty(STDIN_FILENO) && !g_state.picker)
			return EXIT_FAILURE;

		/* Back to the sort prompt, unless a filter must be applied first */
		sel = (sortagain && presel != FILTER) ? SEL_SORT : nextsel(presel);
		sortagain = FALSE;
		if (presel)
			presel = 0;

		switch (sel) {
#ifndef NOMOUSE
		case SEL_CLICK:
			if (getmouse(&event) != OK)
				goto nochange;

			/* A trackpad tap sends press and release at once, which curses reports as a click */
			if (event.bstate == BUTTON1_CLICKED)
				event.bstate = BUTTON1_PRESSED;
			else if (event.bstate == BUTTON2_CLICKED)
				event.bstate = BUTTON2_PRESSED;
			else if (event.bstate == BUTTON3_CLICKED)
				event.bstate = BUTTON3_PRESSED;

			/* Handle clicking on a context at the top */
			if (event.bstate == BUTTON1_PRESSED && event.y == 0) {
				/* Find the context under the pointer, as drawn by redraw() */
				for (r = 0; r < CTX_MAX && event.x >= ctxend[r]; ++r)
					;

				/* If clicked after contexts, go to parent */
				if (r >= CTX_MAX)
					sel = SEL_BACK;
				else if (r >= 0 && r != cfg.curctx) {
					savecurctx(path, ndents ? pdents[cur].name : NULL, r);

					/* Reset the pointers */
					path = g_ctx[r].c_path;
					lastdir = g_ctx[r].c_last;
					lastname = g_ctx[r].c_name;

					goto setwatch_begin;
				}
			}
#endif
			// fallthrough
		case SEL_BACK:
#ifndef NOMOUSE
			if (sel == SEL_BACK) {
#endif
				dir = visit_parent(path, newpath, &presel);
				if (!dir)
					goto nochange;

				/* Save history */
				xstrsncpy(lastname, xbasename(path), NAME_MAX + 1);

				cdprep(lastdir, NULL, path, dir) ? (presel = FILTER) : (watch = TRUE);
				goto begin;
#ifndef NOMOUSE
			}
#endif

#ifndef NOMOUSE
			/* Middle click action */
			if (event.bstate == BUTTON2_PRESSED) {
				presel = middle_click_key;
				goto nochange;
			}
#if NCURSES_MOUSE_VERSION > 1
			/* The wheel over thumbnails scrolls them */
			if ((event.bstate == BUTTON4_PRESSED || event.bstate == BUTTON5_PRESSED)
			    && thumbmax && event.x >= PREVIEW_BORDER_COL) {
				if (!thumb_scroll(event.bstate == BUTTON5_PRESSED ? 1 : -1))
					goto nochange;
				break;
			}

			/* Scroll up */
			if (event.bstate == BUTTON4_PRESSED && ndents && (cfg.rollover || cur)) {
				move_cursor((!cfg.rollover && cur < scroll_lines
						? 0 : (cur + ndents - scroll_lines) % ndents), 0);
				break;
			}

			/* Scroll down */
			if (event.bstate == BUTTON5_PRESSED && ndents
			    && (cfg.rollover || (cur != ndents - 1))) {
				move_cursor((!cfg.rollover && cur >= ndents - scroll_lines)
						? (ndents - 1) : ((cur + scroll_lines) % ndents), 0);
				break;
			}
#endif

			/* Toggle filter mode on left click on last 2 lines */
			if (event.y >= xlines - 2 && event.bstate == BUTTON1_PRESSED) {
				clearfilter();
				cfg.filtermode ^= 1;
				if (cfg.filtermode) {
					presel = FILTER;
					goto nochange;
				}

				/* Start watching the directory */
				watch = TRUE;
				copycurname(lastname);
				goto cdfalse_begin;
			}

			/* Handle clicking on a file */
			if (event.y >= 2 && event.y <= ndents + 1 &&
					(event.bstate == BUTTON1_PRESSED ||
					 event.bstate == BUTTON3_PRESSED)) {
				r = curscroll + (event.y - 2);
				if (r != cur)
					move_cursor(r, 1);
#ifndef NOFIFO
				else if ((event.bstate == BUTTON1_PRESSED) && !g_state.fifomode)
					notify_fifo(TRUE); /* Send clicked path to NNN_FIFO */
#endif
				/* Handle right click selection */
				if (event.bstate == BUTTON3_PRESSED) {
					rightclicksel = 1;
					presel = SELECT;
					goto nochange;
				}

				currentmouse ^= 1;
				clock_gettime(
#ifdef CLOCK_MONOTONIC_RAW
				    CLOCK_MONOTONIC_RAW,
#elif defined(CLOCK_MONOTONIC)
				    CLOCK_MONOTONIC,
#else
				    CLOCK_REALTIME,
#endif
				    &mousetimings[currentmouse]);
				mousedent[currentmouse] = cur;

				/* Single click just selects, double click falls through to SEL_OPEN */
				if ((mousedent[0] != mousedent[1]) ||
				  (((_ABSSUB(mousetimings[0].tv_sec, mousetimings[1].tv_sec) << 30)
				  + (_ABSSUB(mousetimings[0].tv_nsec, mousetimings[1].tv_nsec)))
					> DBLCLK_INTERVAL_NS))
					break;
				/* Double click */
				mousetimings[currentmouse].tv_sec = 0;
				mousedent[currentmouse] = -1;
				sel = SEL_OPEN;
			} else {
				if (cfg.filtermode || filterset())
					presel = FILTER;
				copycurname(lastname);
				goto nochange;
			}
#endif
			// fallthrough
		case SEL_NAV_IN: // fallthrough
		case SEL_OPEN:
			/* Cannot descend in empty directories */
			if (!ndents) {
				cd = FALSE;
				g_state.selbm = 0;
				goto begin;
			}

			pent = &pdents[cur];
			if (!g_state.selbm || !(S_ISLNK(pent->mode) &&
			                        bmtarget(pent->name, path, newpath) &&
			                        xstrsncpy(path, lastdir, PATH_MAX)))
				mkpath(path, pent->name, newpath);
			g_state.selbm = 0;
			DPRINTF_S(newpath);

			/* Visit directory */
			if (pent->flags & DIR_OR_DIRLNK) {
				if (chdir(newpath) == -1) {
					goto warn_nochange;
				}

				cdprep(lastdir, lastname, path, newpath) ? (presel = FILTER) : (watch = TRUE);
				goto begin;
			}

			/* Cannot use stale data in entry, file may be missing by now */
			if (stat(newpath, &sb) == -1) {
				goto warn_nochange;
			}
			DPRINTF_U(sb.st_mode);

			/* Do not open non-regular files */
			if (!S_ISREG(sb.st_mode)) {
				printwait(messages[MSG_UNSUPPORTED], &presel);
				goto nochange;
			}

#ifndef NOFIFO
			if (g_state.fifomode && (sel == SEL_OPEN)) {
				send_to_explorer(&presel); /* Write selection to explorer fifo */
				break;
			}
#endif
			/* If opened as vim plugin and Enter/^M pressed, pick */
			if (g_state.picker && (sel == SEL_OPEN)) {
				if (nselected == 0) /* Pick if none selected */
					appendfpath(newpath, mkpath(path, pent->name, newpath));
				return EXIT_SUCCESS;
			}

			if (sel == SEL_NAV_IN) {
				/* If in listing dir, go to target on `l` or Right on symlink */
				if (listpath && S_ISLNK(pent->mode)
				    && is_prefix(path, listpath, xstrlen(listpath))) {
					if (!realpath(pent->name, newpath)) {
						goto warn_nochange;
					}

					xdirname(newpath);

					if (chdir(newpath) == -1) {
						goto warn_nochange;
					}

					cdprep(lastdir, NULL, path, newpath)
					       ? (presel = FILTER) : (watch = TRUE);
					xstrsncpy(lastname, pent->name, NAME_MAX + 1);
					goto begin;
				}

				/* Open file disabled on right arrow or `l` */
				if (cfg.nonavopen)
					goto nochange;
			}

			if (!sb.st_size) {
				printwait(messages[MSG_EMPTY_FILE], &presel);
				goto nochange;
			}

			if (cfg.useeditor
#ifdef FILE_MIME_OPTS
			    && get_output("file", FILE_MIME_OPTS, newpath, -1, FALSE)
			    && is_prefix(g_buf, "text/", 5)
#else
			    /* no MIME option; guess from description instead */
			    && get_output("file", "-bL", newpath, -1, FALSE)
			    && strstr(g_buf, "text")
#endif
			) {
				spawn(editor, newpath, NULL, NULL, F_CLI);
				resetfilter(&presel);
				continue;
			}

			/* Get the extension for regex match */
			tmp = xextension(pent->name, pent->nlen - 1);
#ifdef PCRE2
			if (tmp) {
				pcre2_match_data *match_data = pcre2_match_data_create_from_pattern(archive_pcre2, NULL);

				if (match_data) {
					r = pcre2_match(archive_pcre2, (PCRE2_SPTR)tmp, pent->nlen - (tmp - pent->name) - 1, 0, 0, match_data, NULL);
					pcre2_match_data_free(match_data);
				}
			} else
				r = 0;

			if (r > 0) {
#else
			if (tmp && !regexec(&archive_re, tmp, 0, NULL, 0)) {
#endif
				r = get_input_in(messages[MSG_ARCHIVE_OPTS], "lxmo\r");
				if (r == ESC)
					goto statusbar_nochange;
				if (r == '\r')
					r = 'l';
				if (r == 'l' || r == 'x') {
					mkpath(path, pent->name, newpath);
					if (!handle_archive(newpath, r)) {
						goto msgwait_nochange;
					}
					if (r == 'l') {
						goto statusbar_nochange;
					}
				}

				if ((r == 'm') && !archive_mount(newpath)) {
					goto msgwait_nochange;
				}

				if (r == 'x' || r == 'm') {
					if (newpath[0])
						set_smart_ctx('+', newpath, &path,
							      ndents ? pdents[cur].name : NULL,
							      &lastname, &lastdir);
					else
						copycurname(lastname);
					clearfilter();
					goto begin;
				}

			}

			/* Invoke desktop opener as last resort */
			spawn(opener, newpath, NULL, NULL, opener_flags);

			/* Move cursor to the next entry if not the last entry */
			if (g_state.autonext && cur != ndents - 1)
				move_cursor_next();
			resetfilter(&presel);
			continue;
		case SEL_THUMBDN: // fallthrough
		case SEL_THUMBUP:
			if (!thumb_scroll(sel == SEL_THUMBDN ? 1 : -1))
				goto nochange;
			break;
		case SEL_NEXT: // fallthrough
		case SEL_PREV: // fallthrough
		case SEL_PGDN: // fallthrough
		case SEL_CTRL_D: // fallthrough
		case SEL_PGUP: // fallthrough
		case SEL_CTRL_U: // fallthrough
		case SEL_HOME: // fallthrough
		case SEL_END: // fallthrough
		case SEL_FIRST: // fallthrough
		case SEL_YOUNG:
			if (ndents) {
				g_state.move = 1;
				handle_screen_move(sel);
			}
			break;
		case SEL_JUMP:
			if (ndents) {
				g_state.showlines = 1;
				redraw(path);
				handle_screen_move(sel);
				g_state.showlines = 0;
			}
			break;
		case SEL_CDHOME: // fallthrough
		case SEL_CDBEGIN: // fallthrough
		case SEL_CDLAST: // fallthrough
		case SEL_CDROOT: // fallthrough
		case SEL_CDGITROOT: // fallthrough
		case SEL_CDPATH:
			dir = (sel == SEL_CDPATH) ? read_cdpath(path, newpath)
				: (sel == SEL_CDHOME) ? home
				: ((sel == SEL_CDBEGIN) ? ipath
				: ((sel == SEL_CDLAST) ? lastdir
				: ((sel == SEL_CDGITROOT) ? get_git_root(path, newpath)
				: "/" /* SEL_CDROOT */)));

			if (sel == SEL_CDPATH && !dir) { /* Cancelled */
				if (cfg.filtermode)
					presel = FILTER;
				goto nochange;
			}

			if (!dir || !*dir) {
				printwait(messages[sel == SEL_CDGITROOT ? MSG_NO_GITROOT : MSG_NOT_SET], &presel);
				goto nochange;
			}

			g_state.selbm = 0;
			if (strcmp(path, dir) == 0) {
				if (dir == ipath || sel == SEL_CDPATH) {
					if (cfg.filtermode)
						presel = FILTER;
					goto nochange;
				}
				dir = lastdir; /* Go to last dir on home/root key repeat */
			}

			if (chdir(dir) == -1) {
				goto msgwait_nochange;
			}

			/* SEL_CDLAST: dir pointing to lastdir; SEL_CDGITROOT: already in newpath */
			if (dir != newpath)
				xstrsncpy(newpath, dir, PATH_MAX); // fallthrough
		case SEL_BMOPEN:
			if (sel == SEL_BMOPEN) {
				r = (int)handle_bookmark(mark, newpath);
				if (r == MSG_SILENT)
					goto statusbar_nochange;
				if (r) {
					printwait(messages[r], &presel);
					goto nochange;
				}

				if (g_state.selbm == 1) { /* Allow filtering in bookmarks directory */
					presel = FILTER;
					bmpick = TRUE;
				}
				if (strcmp(path, newpath) == 0)
					break;
			}

			/* In list mode, retain the last file name to highlight it, if possible */
			cdprep(lastdir, listpath && sel == SEL_CDLAST ? NULL : lastname, path, newpath)
			       ? (presel = FILTER) : (watch = TRUE);
			goto begin;
		case SEL_REMOTE:
			if ((sel == SEL_REMOTE) && !remote_mount(newpath)) {
				goto msgwait_nochange;
			}

			set_smart_ctx('+', newpath, &path,
				      ndents ? pdents[cur].name : NULL, &lastname, &lastdir);
			clearfilter();
			goto begin;
		case SEL_CYCLE: // fallthrough
		case SEL_CYCLER: // fallthrough
		case SEL_CTX1: // fallthrough
		case SEL_CTX2: // fallthrough
		case SEL_CTX3: // fallthrough
		case SEL_CTX4:
		case SEL_CTX5:
		case SEL_CTX6:
		case SEL_CTX7:
		case SEL_CTX8:
			r = handle_context_switch(sel);
			if (r < 0)
				continue;

			savecurctx(path, ndents ? pdents[cur].name : NULL, r);

			/* Reset the pointers */
			path = g_ctx[r].c_path;
			lastdir = g_ctx[r].c_last;
			lastname = g_ctx[r].c_name;
			tmp = g_ctx[r].c_fltr;

			if (cfg.filtermode || ((tmp[0] == FILTER || tmp[0] == RFILTER) && tmp[1]))
				presel = FILTER;
			else
				watch = TRUE;

			goto begin;
		case SEL_MARK:
			free(mark);
			mark = xstrdup(path);
			if (!mark) {
				printwarn(&presel);
				goto nochange;
			}
			printwait(mark, &presel);
			goto nochange;
		case SEL_BMARK:
			add_bookmark(path, newpath, &presel);
			goto nochange;
		case SEL_FLTR:
			/* Unwatch dir if we are still in a filtered view */
#ifdef LINUX_INOTIFY
			if (inotify_wd >= 0) {
				inotify_rm_watch(inotify_fd, inotify_wd);
				inotify_wd = -1;
			}
#elif defined(BSD_KQUEUE)
			if (event_fd >= 0) {
				close(event_fd);
				event_fd = -1;
			}
#elif defined(HAIKU_NM)
			if (haiku_nm_active) {
				haiku_stop_watch(haiku_hnd);
				haiku_nm_active = FALSE;
			}
#endif
			presel = filterentries(path, lastname);
			r = bmpick;
			bmpick = FALSE;
			if (presel == ESC) {
				presel = 0;
				/* Esc at the bookmark prompt goes back to the directory we came from */
				if (r && g_state.selbm && chdir(lastdir) == 0) {
					g_state.selbm = 0;
					xstrsncpy(newpath, lastdir, PATH_MAX);
					cdprep(lastdir, NULL, path, newpath) ? (presel = FILTER) : (watch = TRUE);
					goto begin;
				}
				break;
			}
			if (presel == FILTER) { /* Refresh dir and filter again */
				goto cdfalse_begin;
			}
			goto nochange;
		case SEL_MFLTR: // fallthrough
		case SEL_HIDDEN: // fallthrough
		case SEL_TYPEVIEW: // fallthrough
		case SEL_DETAIL: // fallthrough
		case SEL_GITSTATUS: // fallthrough
		case SEL_NOPERMS: // fallthrough
		case SEL_TIMEFMT: // fallthrough
		case SEL_NOCLOCK: // fallthrough
		case SEL_STATUSLINE: // fallthrough
		case SEL_MSGDONE: // fallthrough
		case SEL_NODIRSIZE: // fallthrough
		case SEL_PREVIEW: // fallthrough
		case SEL_SORT:
			switch (sel) {
			case SEL_MFLTR:
				cfg.filtermode ^= 1;
				if (cfg.filtermode) {
					resetfilter(&presel);
					goto nochange;
				}

				watch = TRUE; // fallthrough
			case SEL_HIDDEN: // fallthrough
			case SEL_TYPEVIEW:
				if (sel == SEL_HIDDEN || sel == SEL_TYPEVIEW) {
					static const char * const typemsg[] = {
						"show: all", "show: files", "show: folders",
					};
					const char *msg;

					if (sel == SEL_HIDDEN) {
						cfg.showhidden ^= 1;
						msg = cfg.showhidden ? "hidden: shown" : "hidden: off";
					} else {
						cfg.typeview = (cfg.typeview + 1) % ELEMENTS(typemsg);
						msg = typemsg[cfg.typeview];
					}
					if (cfg.filtermode)
						presel = FILTER;
					else { /* a message would take over the filter prompt */
						gitstat_notice = msg;
						noticeredraw = noticelong = TRUE;
					}
					clearfilter();
				}
				copycurname(lastname);
				goto cdfalse_begin;
			case SEL_GITSTATUS:
				/* off -> status -> tracked only -> off */
				if (!cfg.normalgit) {
					cfg.normalgit = 1;
					gitstat_notice = "git: status";
				} else if (!cfg.gitonly) {
					cfg.gitonly = 1;
					gitstat_notice = "git: tracked only";
				} else {
					cfg.normalgit = cfg.gitonly = 0;
					gitstat_notice = "git: off";
				}
				noticelong = TRUE;
				copycurname(lastname);
				goto cdfalse_begin;
			case SEL_DETAIL:
				detailauto = FALSE;
				cfg.showdetail ^= 1;
				cfg.blkorder = 0;
				continue;
			case SEL_NOPERMS:
				cfg.noperms ^= 1;
				gitstat_notice = cfg.noperms ? "perms off" : "perms on";
				noticeredraw = TRUE;
				continue;
			case SEL_TIMEFMT:
				/* YYYY-MM-DD -> -y -> -Y -> -Z -> off -> YYYY-MM-DD */
				if (cfg.notime) {
					cfg.notime = 0;
				} else if (!cfg.compacttime) {
					cfg.compacttime = 1;
					cfg.ustime = 0;
					cfg.todaytime = 0;
				} else if (!cfg.ustime && !cfg.todaytime) {
					cfg.ustime = 1;
				} else if (cfg.ustime) {
					cfg.ustime = 0;
					cfg.todaytime = 1;
				} else {
					cfg.compacttime = 0;
					cfg.todaytime = 0;
					cfg.notime = 1;
				}
				continue;
			case SEL_MSGDONE:
				continue;
			case SEL_NOCLOCK:
				cfg.noclock ^= 1;
				continue;
			case SEL_STATUSLINE:
				hidestatus ^= 1;
				continue;
			case SEL_NODIRSIZE:
				/* dirs + files -> files only -> none -> dirs + files */
				fitcount = -1;
				cfg.hidedusz = 1;
				if (!cfg.nodirsize) {
					cfg.nodirsize = 1;
					gitstat_notice = "sizes: files only";
				} else if (!cfg.nosize) {
					cfg.nosize = 1;
					gitstat_notice = "sizes: off";
				} else {
					cfg.nodirsize = cfg.nosize = 0;
					gitstat_notice = "sizes: dirs + files";
				}
				noticeredraw = noticelong = TRUE;
				continue;
			case SEL_PREVIEW:
				cfg.preview ^= 1;
				if (cfg.preview && !PREVIEW_FITS) {
					static char narrowmsg[48];

					snprintf(narrowmsg, sizeof(narrowmsg),
						 "Preview needs %d columns (now %d)",
						 (MIN_PREVIEW_COLS * 2) + 5, xcols);
					gitstat_notice = narrowmsg;
				}
				continue;
			default: /* SEL_SORT */
				build_sortprompt();
				r = get_input_in(sortprompt, "adestvnq\r"); /* Other keys are ignored */
				if (r == ESC || r == 'q' || r == '\r') /* Enter keeps the current sort */
					goto statusbar_nochange;
				if (r == 'n') /* The name pill is the old clear, which is not a key here */
					r = 'c';
				if (r == sort_curkey() && r != 'v') /* The current key again reverses its direction */
					r = 'r'; /* Only resorts: no reload for d and a */
				r = set_sort_flags(r);
				fitcount = -1; /* Leaving or entering disk usage changes the sizes shown */
				sortagain = TRUE; /* Stay at the prompt until Esc */
			}

			if (cfg.filtermode || filterset())
				presel = FILTER;

			/* A new order starts at the top, not on the hovered entry */
			if (ndents) {
				if (r == 'd' || r == 'a') {
					lastname[0] = '\0';
					presel = 0;
					goto begin;
				}

				ENTSORT(pdents, ndents, entrycmpfn);
				move_cursor(0, 0);
			}
			continue;
		case SEL_STATS: // fallthrough
		case SEL_CHMODX:
			if (ndents) {
				tmp = (listpath && xstrcmp(path, listpath) == 0) ? listroot : path;

				if ((sel == SEL_STATS && !show_stats(newpath, tmp))
				    || (sel == SEL_CHMODX && !xchmod(newpath, tmp))) {
					goto warn_nochange;
				}
			}
			break;
		case SEL_FIND:
		{
			static char found[PATH_MAX];

			if (!find_below(g_ctx[cfg.curctx].c_fltr + 1, found)) {
				redraw(path);
				if (findtotal)
					presel = FILTER;
				goto nochange;
			}
			findtotal = 0;
			mkpath(path, found, newpath);
			xstrsncpy(lastname, xbasename(newpath), NAME_MAX + 1);
			xdirname(newpath);
			if (chdir(newpath) == -1) {
				redraw(path);
				goto warn_nochange;
			}
			if (strcmp(path, newpath) == 0)
				clearfilter();
			else
				cdprep(lastdir, NULL, path, newpath) ? (presel = FILTER) : (watch = TRUE);
			goto begin;
		}
		case SEL_REDRAW: // fallthrough
		case SEL_RENAMEMUL: // fallthrough
		case SEL_HELP: // fallthrough
		case SEL_AUTONEXT: // fallthrough
		case SEL_EDIT: // fallthrough
		case SEL_LOCK:
		{
			bool refresh = FALSE;

			if (ndents)
				mkpath(path, pdents[cur].name, newpath);
			else if (sel == SEL_EDIT) /* Avoid trying to edit a non-existing file */
				goto nochange;

			switch (sel) {
			case SEL_REDRAW:
				refresh = TRUE;
				break;
			case SEL_RENAMEMUL:
			{
				int pick = get_cur_or_sel(MSG_ALL_SEL);

				if (!pick) {
					cancelled();
					goto nochange;
				}

				endselection(TRUE);
				setenv("NNN_INCLUDE_HIDDEN", xitoa(cfg.showhidden), 1);
				/* 1: rename the selection, 2: the current directory (the plugin must not ask) */
				setenv("NNN_PREFER_SELECTION", pick == 's' ? "1" : "2", 1);
				setenv("NNN_LIST", listpath ? listroot : "", 1);

				if (!(getutil(utils[UTIL_BASH])
				      && plugscript(utils[UTIL_NMV], F_CLI))
#ifndef NOBATCH
				    && (!getutil(SED) || !batch_rename(pick))
#endif
				) {
#ifndef NOBATCH
					if (!getutil(SED)) {
						static const char nosed_help[] =
							"Batch rename needs " SED "\n"
							"\n"
							"Install it:  brew install gsed\n"
							"\n"
							"Press q to close.\n";

						show_content_in_floating_window((char *)nosed_help,
									       xstrlen(nosed_help), NULL, FALSE);
						goto nochange;
					}
#endif
					printwait(messages[MSG_FAILED], &presel);
					goto nochange;
				}
				clearselection();
				refresh = TRUE;
				break;
			}
			case SEL_HELP:
				show_help(path); // fallthrough
			case SEL_AUTONEXT:
				if (sel == SEL_AUTONEXT)
					g_state.autonext ^= 1;
				if (cfg.filtermode)
					presel = FILTER;
				copycurname(lastname);
				goto nochange;
			case SEL_EDIT:
				if (!(g_state.picker || g_state.fifomode))
					spawn(editor, newpath, NULL, NULL, F_CLI);
				continue;
			default: /* SEL_LOCK */
				lock_terminal();
				break;
			}

			/* In case of successful operation, reload contents */

			/* Continue in type-to-nav mode, if enabled */
			if ((cfg.filtermode || filterset()) && !refresh) {
				presel = FILTER;
				goto nochange;
			}

			/* Save current */
			copycurname(lastname);
			/* Repopulate as directory content may have changed */
			goto cdfalse_begin;
		}
		case SEL_SEL:
			if (!ndents)
				goto nochange;

			startselection();
			if (g_state.rangesel)
				g_state.rangesel = 0;

			/* Toggle selection status */
			pdents[cur].flags ^= FILE_SELECTED;

			if (pdents[cur].flags & FILE_SELECTED) {
				++nselected;
				appendfpath(newpath, mkpath(path, pdents[cur].name, newpath));
				writesel(pselbuf, selbufpos - 1); /* Truncate NULL from end */
			} else {
				--nselected;
				rmfromselbuf(mkpath(path, pdents[cur].name, g_sel));
			}

#ifndef NOX11
			copytoclipboard();
#endif
#ifndef NOMOUSE
			if (rightclicksel)
				rightclicksel = 0;
			else
#endif
				/* move cursor to the next entry if this is not the last entry */
				if (!g_state.stayonsel && (cur != ndents - 1))
					move_cursor_next();
			break;
		case SEL_SELMUL:
			if (!ndents)
				goto nochange;

			startselection();
			g_state.rangesel ^= 1;

			if (stat(path, &sb) == -1) {
				goto warn_nochange;
			}

			if (g_state.rangesel) { /* Range selection started */
				inode = sb.st_ino;
				selstartid = cur;
				continue;
			}

			if (inode != sb.st_ino) {
				printwait(messages[MSG_DIR_CHANGED], &presel);
				goto nochange;
			}

			if (cur < selstartid) {
				selendid = selstartid;
				selstartid = cur;
			} else
				selendid = cur;

			/* Clear selection on repeat on same file */
			if (selstartid == selendid) {
				resetselind();
				clearselection();
				break;
			} // fallthrough
		case SEL_SELALL: // fallthrough
		case SEL_SELINV:
			if (sel == SEL_SELALL || sel == SEL_SELINV) {
				if (!ndents)
					goto nochange;

				startselection();
				if (g_state.rangesel)
					g_state.rangesel = 0;

				selstartid = 0;
				selendid = ndents - 1;
			}

			if ((nselected > LARGESEL) || (nselected && (ndents > LARGESEL))) {
				printmsg("processing...");
				refresh();
			}

			r = scanselforpath(path, TRUE); /* Get path length suffixed by '/' */
			((sel == SEL_SELINV) && findselpos)
				? invertselbuf(r) : addtoselbuf(r, selstartid, selendid);

#ifndef NOX11
			copytoclipboard();
#endif
			continue;
		case SEL_CPNAME: // fallthrough
		case SEL_CPPATH:
			r = yankentries(path, sel == SEL_CPPATH);
			if (!r) {
				printwait(messages[MSG_0_SELECTED], &presel);
				goto nochange;
			}

			snprintf(g_buf, CMD_LEN_MAX, "%d %s copied%s", r,
				 sel == SEL_CPPATH ? "path(s)" : "name(s)",
				 r > 1 ? " (^g pastes the first)" : " (^g pastes in prompts)");
			printwait(g_buf, &presel);
			goto nochange;
		case SEL_SELEDIT:
			r = editselection(FALSE);
			if (r <= 0) {
				r = !r ? MSG_0_SELECTED : MSG_FAILED;
				printwait(messages[r], &presel);
			} else {
#ifndef NOX11
				copytoclipboard();
#endif
				cfg.filtermode ?  presel = FILTER : statusbar(path);
			}
			goto begin;
		case SEL_CP: // fallthrough
		case SEL_MV: // fallthrough
		case SEL_CPMVAS: // fallthrough
		case SEL_TRASH: // fallthrough
		case SEL_RM_RF:
		{
			if ((sel == SEL_TRASH) || (sel == SEL_RM_RF)) {
				r = get_cur_or_sel(MSG_CUR_SEL_S);
				if (!r) {
					goto statusbar_nochange;
				}

				if (r == 'c') {
					tmp = (listpath && xstrcmp(path, listpath) == 0)
					      ? listroot : path;
					mkpath(tmp, pdents[cur].name, newpath);
					if (!xrm(newpath, trashcmd && sel == SEL_TRASH))
						continue;

					xrmfromsel(tmp, newpath);

					copynextname(lastname);

					if (cfg.filtermode || filterset())
						presel = FILTER;
					goto cdfalse_begin;
				}
			}

			(nselected == 1 && (sel == SEL_CP || sel == SEL_MV))
				? mkpath(path, xbasename(pselbuf), newpath)
				: (newpath[0] = '\0');

			endselection(TRUE);

			if (!cpmvrm_selection(sel, path)) {
				goto msgwait_nochange;
			}

			if (cfg.filtermode)
				presel = FILTER;
			clearfilter();

#ifndef NOX11
			/* Show notification on operation complete */
			if (cfg.x11)
				plugscript(utils[UTIL_NTFY], F_NOWAIT | F_NOTRACE);
#endif

			if (newpath[0] && !access(newpath, F_OK))
				xstrsncpy(lastname, xbasename(newpath), NAME_MAX+1);
			else
				copycurname(lastname);
			goto cdfalse_begin;
		}
		case SEL_ARCHIVE: // fallthrough
		case SEL_OPENWITH: // fallthrough
		case SEL_NEW: // fallthrough
		case SEL_RENAME:
		{
			int ret = 'n';
			size_t len;
			const char *self = NULL; /* The one entry being archived: its name is suggested */

			if (!ndents && (sel == SEL_OPENWITH || sel == SEL_RENAME))
				break;

			if (sel != SEL_OPENWITH)
				endselection(TRUE);

			switch (sel) {
			case SEL_ARCHIVE:
				r = get_cur_or_sel(MSG_CUR_SEL_S);
				if (!r) {
					goto statusbar_nochange;
				}

				if (r == 's') {
					if (!selsafe()) {
						goto msgwait_nochange;
					}

					if (selbufpos && nselected == 1)
						self = xbasename(pselbuf);
				} else
					self = pdents[cur].name;

				/* Several files: suggest the name of the current directory */
				tmp = ask_archive_name(self ? self : xbasename(path), r == 'c', path, newpath);
				break;
			case SEL_OPENWITH:
#ifndef NORL
				if (g_state.picker || g_state.xprompt) {
#endif
					tmp = xreadline(NULL, messages[MSG_OPEN_WITH]);
#ifndef NORL
				} else
					tmp = getreadline(messages[MSG_OPEN_WITH]);
#endif
				break;
			case SEL_NEW:
				if (!pkey) {
					r = get_input(messages[MSG_NEW_OPTS]);
					if (r == '\r')
						r = 'f';
					tmp = NULL;
				} else {
					r = 'f';
					tmp = g_ctx[0].c_name;
					pkey = '\0';
				}

				if (r == 'f' || r == 'd')
					tmp = xreadline(tmp, messages[MSG_NEW_PATH]);
				else if (r == 's' || r == 'h')
					tmp = xreadline((nselected == 1 && cfg.prefersel) ? xbasename(pselbuf) : NULL,
						messages[nselected <= 1 ? MSG_NEW_PATH : MSG_LINK_PREFIX]);
				else
					tmp = NULL;
				break;
			default: /* SEL_RENAME */
				tmp = xreadline(pdents[cur].name, "");
				break;
			}

			if (!tmp || !*tmp || is_bad_len_or_dir(tmp))
				break;

			switch (sel) {
			case SEL_ARCHIVE:
				tmp = abspath(tmp, NULL, newpath);
				if (!tmp)
					continue;
				if (!(access(tmp, F_OK) || get_yn(messages[MSG_OVERWRITE]) == 'y')) {
					goto statusbar_nochange;
				}

				if (r == 's') {
					int rel = sel_paths_in_dir(path) ? get_yn(messages[MSG_ARCHIVE_RLTV]) : 'n';

					if (rel == ESC) /* Cancel: nothing is created */
						goto statusbar_nochange;
					archive_selection(get_archive_cmd(tmp), tmp, path, rel == 'y');
				} else
					spawn(get_archive_cmd(tmp), tmp, pdents[cur].name, NULL, archiveflags);

				if (tmp && (access(tmp, F_OK) == 0)) { /* File created */
					if (r == 's')
						clearselection(); /* Archive operation complete */

					/* Check if any entry is created in the current directory */
					tmp = get_cwd_entry(path, tmp, &len);
					if (tmp) {
						xstrsncpy(lastname, tmp, len + 1);
						clearfilter(); /* Archive name may not match */
					} if (cfg.filtermode)
						presel = FILTER;
					goto cdfalse_begin;
				}
				continue;
			case SEL_OPENWITH:
				if (!cmd_exists(tmp)) {
					printwait(messages[MSG_NOT_FOUND], &presel);
					copycurname(lastname);
					goto nochange;
				}
				if (handle_openwith(path, pdents[cur].name, newpath, tmp)) {
					char note[NAME_MAX + 64];

					snprintf(note, sizeof(note), "launched %.*s (no terminal; terminal apps need c)",
						 (int)strcspn(tmp, " \t"), tmp);
					printwait(note, &presel);
					copycurname(lastname);
					goto nochange;
				}

				cfg.filtermode ?  presel = FILTER : statusbar(path);
				copycurname(lastname);
				goto nochange;
			case SEL_RENAME:
				r = 0;
				/* Skip renaming to same name */
				if (strcmp(tmp, pdents[cur].name) == 0) {
					tmp = xreadline(pdents[cur].name, messages[MSG_COPY_NAME]);
					if (!tmp || !tmp[0] || is_bad_len_or_dir(tmp)
					    || !strcmp(tmp, pdents[cur].name)) {
						cfg.filtermode ?  presel = FILTER : statusbar(path);
						copycurname(lastname);
						goto nochange;
					}
					ret = 'd';
				}
				break;
			default: /* SEL_NEW */
				break;
			}

			if (!(r == 's' || r == 'h')) {
				tmp = abspath(tmp, path, newpath);
				if (!tmp) {
					goto warn_nochange;
				}
			}

			/* Check if another file with same name exists */
			if (lstat(tmp, &sb) == 0) {
				if ((sel == SEL_RENAME) || ((r == 'f') && (S_ISREG(sb.st_mode)))) {
					/* Overwrite file with same name? */
					if (get_yn(messages[MSG_OVERWRITE]) != 'y')
						break;
				} else {
					/* Do nothing for SEL_NEW if a non-regular entry exists */
					printwait(messages[MSG_EXISTS], &presel);
					goto nochange;
				}
			}

			if (sel == SEL_RENAME) {
				/* Rename the file */
				if (ret == 'd')
					spawn("cp -rp --", pdents[cur].name, tmp, NULL, F_SILENT);
				else if (rename(pdents[cur].name, tmp) != 0) {
					goto warn_nochange;
				}

				/* Check if any entry is created in the current directory */
				tmp = get_cwd_entry(path, tmp, &len);
				if (tmp)
					xstrsncpy(lastname, tmp, len + 1);
				/* Directory must be reloeaded for rename case */
			} else { /* SEL_NEW */
				presel = 0;

				/* Check if it's a dir or file */
				if (r == 'f' || r == 'd') {
					ret = xmktree(tmp, r == 'f' ? FALSE : TRUE, TRUE);
				} else if (r == 's' || r == 'h') {
					if (nselected > 1 && tmp[0] == '@' && tmp[1] == '\0')
						tmp[0] = '\0';
					ret = xlink(tmp, path, (ndents ? pdents[cur].name : NULL), newpath, r);
				}

				if (!ret)
					printwarn(&presel);

				if (ret <= 0)
					goto nochange;

				if (r == 'f' || r == 'd') {
					tmp = get_cwd_entry(path, tmp, &len);
					if (tmp)
						xstrsncpy(lastname, tmp, len + 1);
					else
						continue; /* No change in directory */
				} else if (ndents) {
					if (cfg.filtermode)
						presel = FILTER;
					copycurname(lastname);
				}
			}
			clearfilter();

			goto cdfalse_begin;
		}
		case SEL_PLUGIN:
			/* Check if directory is accessible */
			if (!xdiraccess(plgpath)) {
				goto warn_nochange;
			}

			lazy_parse_plug();
			if (!pkey) {
				wint_t wc = 0;

				/* A key typed in time (or sent by Alt+key) runs without the popup */
				timeout(PLUG_POPUP_DELAY);
				r = (get_wch(&wc) == OK && wc <= 0x7f) ? (int)wc : 0;
				settimeout();

				/* Esc and ? are not plugin keys; any other key must be one */
				while (r != ESC && r != '?' && (!r || !get_kv_val(plug, NULL, r, maxplug, NNN_PLUG))) {
					r = pick_plugkey(newpath);
					if (r == '\r' || r == CONTROL('F')) /* Act on the highlighted row */
						break;
				}
			} else {
				r = pkey;
				pkey = '\0';
			}

			if (r == ESC)
				goto statusbar_nochange;

			if (r == CONTROL('F')) { /* Show the plugin in its folder, to inspect or edit */
				char *slash = strrchr(newpath, '/'), *pdir = plgpath, sub[PATH_MAX];

				if (slash) { /* A plugin in a sub-folder: show that folder */
					*slash++ = '\0';
					mkpath(plgpath, newpath, sub);
					pdir = sub;
				}
				if (chdir(pdir) == -1)
					goto warn_nochange;
				cdprep(lastdir, NULL, path, pdir) ? (presel = FILTER) : (watch = TRUE);
				xstrsncpy(lastname, slash ? slash : newpath, NAME_MAX + 1); /* The plugin to hover */
				goto begin;
			}

			endselection(FALSE);
			if (r == '\r') /* A plugin without a key */
				tmp = newpath;
			else if (r == '?') {
				setenv("NNN_PLUGLIST", plgpath, 1);
				tmp = "!>\"$NNN_PLUGLIST/.pluglist\"";
			} else
				tmp = get_kv_val(plug, NULL, r, maxplug, NNN_PLUG);
			if (!tmp) /* An Alt+key that is not a plugin key */
				goto statusbar_nochange;

			if (tmp[0] == '-' && tmp[1]) {
				++tmp;
				r = FALSE; /* Do not refresh dir after completion */
			} else
				r = TRUE;

			enum action action;

			do {
				action = SEL_MAX;

				if (!run_plugin(&path, tmp, (ndents ? pdents[cur].name : NULL), openfile,
						&lastname, &lastdir, &action)) {
					printwait(messages[MSG_FAILED], &presel);
					goto nochange;
				}

				if (g_state.picked)
					return EXIT_SUCCESS;
			} while (handle_cur_move(action));

			if (!openfile[0])
				copycurname(lastname);

			if (!r) {
				cfg.filtermode ? presel = FILTER : statusbar(path);
				break;
			}
			setdirwatch();
			goto begin;
		case SEL_SELSIZE:
			showselsize(path);
			goto nochange;
		case SEL_DUSEL:
			dusel(path);
			goto nochange;
		case SEL_SHELL: // fallthrough
		case SEL_LAUNCH: // fallthrough
		case SEL_PROMPT:
			r = handle_cmd(sel, path, newpath);

			/* Continue in type-to-nav mode, if enabled */
			if (cfg.filtermode)
				presel = FILTER;

			/* Save current */
			copycurname(lastname);

			if (!r)
				goto nochange;

			/* Repopulate as directory content may have changed */
			goto cdfalse_begin;
		case SEL_UMOUNT:
			presel = MSG_ZERO;
			if (!unmount((ndents ? pdents[cur].name : NULL), newpath, &presel, path)) {
				if (presel == MSG_ZERO)
					statusbar(path);
				goto nochange;
			}

			/* Dir removed, go to next entry */
			copynextname(lastname);
			goto cdfalse_begin;
#ifndef NOSSN
		case SEL_SESSIONS:
			r = get_input(messages[MSG_SSN_OPTS]);

			if (r == 's') {
				tmp = xreadline(!curssn[0] || ((curssn[0] == '@') && !curssn[1]) ? NULL : curssn,
					messages[MSG_SSN_NAME]);
				if (tmp && *tmp)
					save_session(tmp, &presel);
			} else if ((r == 'l' || r == 'r') && load_session(NULL, &path, &lastdir, &lastname, r == 'r')) {
				goto setwatch_begin;
			}

			goto statusbar_nochange;
#endif
		case SEL_EXPORT:
			export_file_list();
			cfg.filtermode ?  presel = FILTER : statusbar(path);
			goto nochange;
		case SEL_TIMETYPE:
			if (!set_time_type(&presel))
				goto nochange;
			if (cfg.timeorder) /* As above */
				lastname[0] = '\0';
			else
				copycurname(lastname);
			goto cdfalse_begin;
		case SEL_REOPENCTX:
			if ((g_state.closedctx != CTX_INVALID)
			    && !g_ctx[g_state.closedctx].c_cfg.ctxactive) {
				r = g_state.closedctx;
				g_state.closedctx = CTX_INVALID;
				g_ctx[r].c_cfg.ctxactive = 1;
				g_ctx[r].c_cfg.curctx = r;
				path = g_ctx[r].c_path;
				lastdir = g_ctx[r].c_last;
				lastname = g_ctx[r].c_name;
				setcfg(g_ctx[r].c_cfg);
				goto setwatch_begin;
			}
			goto statusbar_nochange;
		case SEL_QUITCTX: // fallthrough
		case SEL_QUITCD: // fallthrough
		case SEL_QUIT:
		case SEL_QUITERR:
			if (sel == SEL_QUITCTX) {
				int ctx = cfg.curctx;

				/* Check if we have a valid last context to return to */
				if ((g_state.lastctx != CTX_INVALID) && g_ctx[g_state.lastctx].c_cfg.ctxactive) {
					r = g_state.lastctx;
					g_state.lastctx = CTX_INVALID;
				} else { /* Find previous active context */
					for (r = (ctx - 1) & (CTX_MAX - 1);
					     (r != ctx) && !g_ctx[r].c_cfg.ctxactive;
					     r = ((r - 1) & (CTX_MAX - 1))) {
					};
				}

				if (r != ctx) {
					g_ctx[ctx].c_cfg = cfg;
					if (ndents)
						xstrsncpy(g_ctx[ctx].c_name, pdents[cur].name, NAME_MAX + 1);
					else
						g_ctx[ctx].c_name[0] = '\0';
					g_state.closedctx = ctx;
					g_ctx[ctx].c_cfg.ctxactive = 0;

					/* Switch to next active context */
					path = g_ctx[r].c_path;
					lastdir = g_ctx[r].c_last;
					lastname = g_ctx[r].c_name;

					g_ctx[r].c_cfg.curctx = r;
					setcfg(g_ctx[r].c_cfg);

					goto setwatch_begin;
				}
			} else if (!g_state.forcequit) {
				for (r = 0; r < CTX_MAX; ++r)
					if (r != cfg.curctx && g_ctx[r].c_cfg.ctxactive) {
						r = get_yn(messages[MSG_QUIT_ALL]);
						break;
					}

				if (!(r == CTX_MAX || r == 'y'))
					break; // fallthrough
			}

			/* CD on Quit */
			tmp = getenv("NNN_TMPFILE");
			if ((sel == SEL_QUITCD) || tmp) {
				write_lastdir(path, tmp);
				/* ^G is a way to quit picker mode without picking anything */
				if ((sel == SEL_QUITCD) && g_state.picker)
					selbufpos = 0;
			}

			if (sel != SEL_QUITERR)
				return EXIT_SUCCESS;

			if (selbufpos && !g_state.picker) {
				/* Pick files to stdout and exit */
				g_state.picker = 1;
				free(selpath);
				selpath = NULL;
				return EXIT_SUCCESS;
			}

			return EXIT_FAILURE;
		default:
			if (xlines != LINES || xcols != COLS)
				continue;

			if (idletimeout && idle == idletimeout) {
				lock_terminal(); /* Locker */
				idle = 0;
			}

			copycurname(lastname);
			goto nochange;
		} /* switch (sel) */
	}

cdfalse_begin:
	cd = FALSE;
	goto begin;
setwatch_begin:
	setdirwatch();
	goto begin;
warn_nochange:
	printwarn(&presel);
	goto nochange;
msgwait_nochange:
	presel = MSGWAIT;
	goto nochange;
statusbar_nochange:
	statusbar(path);
	goto nochange;
}

static char *make_tmp_tree(char **paths, ssize_t entries, const char *prefix)
{
	/* tmpdir holds the full path */
	/* tmp holds the path without the tmp dir prefix */
	int err;
	struct stat sb;
	char *slash, *tmp;
	ssize_t len = xstrlen(prefix);
	char *tmpdir = malloc(PATH_MAX);

	if (!tmpdir) {
		DPRINTF_S(strerror(errno));
		return NULL;
	}

	tmp = tmpdir + tmpfplen - 1;
	xstrsncpy(tmpdir, g_tmpfpath, tmpfplen);
	xstrsncpy(tmp, "/nnnXXXXXX", 11);

	/* Points right after the base tmp dir */
	tmp += 10;

	/* handle the case where files are directly under / */
	if (!prefix[1] && (prefix[0] == '/'))
		len = 0;

	if (!mkdtemp(tmpdir)) {
		free(tmpdir);

		DPRINTF_S(strerror(errno));
		return NULL;
	}

	listpath = tmpdir;

	for (ssize_t i = 0; i < entries; ++i) {
		if (!paths[i])
			continue;

		err = stat(paths[i], &sb);
		if (err && errno == ENOENT)
			continue;

		/* Don't copy the common prefix */
		xstrsncpy(tmp, paths[i] + len, xstrlen(paths[i]) - len + 1);

		/* Get the dir containing the path */
		slash = xmemrchr((uchar_t *)tmp, '/', xstrlen(paths[i]) - len);
		if (slash)
			*slash = '\0';

		if (access(tmpdir, F_OK)) /* Create directory if it doesn't exist */
			xmktree(tmpdir, TRUE, TRUE);

		if (slash)
			*slash = '/';

		if (symlink(paths[i], tmpdir)) {
			DPRINTF_S(paths[i]);
			DPRINTF_S(strerror(errno));
		}
	}

	/* Get the dir in which to start */
	*tmp = '\0';
	return tmpdir;
}

static char *load_input(int fd, const char *path)
{
	size_t i, chunk_count = 1, chunk = 512UL * 1024 /* 512 KiB chunk size */, entries = 0;
	char *input = malloc(sizeof(char) * chunk), *tmpdir = NULL;
	char cwd[PATH_MAX], *next;
	size_t offsets[LIST_FILES_MAX];
	char **paths = NULL;
	ssize_t input_read, total_read = 0, off = 0;
	int msgnum = 0;

	if (!input) {
		DPRINTF_S(strerror(errno));
		return NULL;
	}

	if (!path) {
		if (!getcwd(cwd, PATH_MAX)) {
			free(input);
			return NULL;
		}
	} else
		xstrsncpy(cwd, path, PATH_MAX);

	while (chunk_count < LIST_INPUT_MAX / chunk && !msgnum) {
		input_read = read(fd, input + total_read, chunk);
		if (input_read < 0) {
			if (errno == EINTR)
				continue;

			DPRINTF_S(strerror(errno));
			goto malloc_1;
		}

		if (input_read == 0)
			break;

		total_read += input_read;

		while (off < total_read) {
			next = memchr(input + off, '\0', total_read - off);
			if (!next)
				break;
			++next;

			if (next - input == off + 1) {
				off = next - input;
				continue;
			}

			if (entries == LIST_FILES_MAX) {
				msgnum = MSG_FILE_LIMIT;
				break;
			}

			offsets[entries++] = off;
			off = next - input;
		}

		/* We don't need to allocate another chunk */
		if (chunk_count > (total_read + chunk - 1) / chunk)
			continue;

		/* We can never need more than one additional chunk */
		++chunk_count;
		if (chunk_count > LIST_INPUT_MAX / chunk) {
			msgnum = MSG_SIZE_LIMIT;
			break;
		}

		input = xrealloc(input, chunk_count * chunk);
		if (!input)
			goto malloc_1;
	}

	/* We close fd outside this function. Any extra data is left to the kernel to handle */

	if (off != total_read) {
		if (entries == LIST_FILES_MAX)
			msgnum = MSG_FILE_LIMIT;
		else
			offsets[entries++] = off;
	}

	DPRINTF_D(entries);
	DPRINTF_D(total_read);
	DPRINTF_D(chunk_count);

	if (!entries) {
		msgnum = MSG_0_ENTRIES;
		goto malloc_1;
	}

	input[total_read] = '\0'; // NOLINT

	paths = malloc(entries * sizeof(char *));
	if (!paths)
		goto malloc_1;

	for (i = 0; i < entries; ++i)
		paths[i] = input + offsets[i];

	listroot = malloc(sizeof(char) * PATH_MAX);
	if (!listroot)
		goto malloc_1;
	listroot[0] = '\0';

	DPRINTF_S(paths[0]);

	for (i = 0; i < entries; ++i) {
		if (paths[i][0] == '\n' || selforparent(paths[i])) {
			paths[i] = NULL;
			continue;
		}

		paths[i] = abspath(paths[i], cwd, NULL);
		if (!paths[i]) {
			entries = i; // free from the previous entry
			goto malloc_2;
		}

		DPRINTF_S(paths[i]);

		xstrsncpy(g_buf, paths[i], PATH_MAX);
		if (!common_prefix(xdirname(g_buf), listroot)) {
			entries = i + 1; // free from the current entry
			goto malloc_2;
		}

		DPRINTF_S(listroot);
	}

	DPRINTF_S(listroot);

	if (listroot[0])
		tmpdir = make_tmp_tree(paths, entries, listroot);

malloc_2:
	for (i = 0; i < entries; ++i)
		free(paths[i]);
malloc_1:
	if (msgnum) { /* Check if we are past init stage and show msg */
		if (home) {
			printmsg(messages[msgnum]);
			xdelay(XDELAY_INTERVAL_MS << 2);
		} else {
			msg(messages[msgnum]);
			usleep(XDELAY_INTERVAL_MS << 2);
		}
	}

	free(input);
	free(paths);
	return tmpdir;
}

static void check_key_collision(void)
{
	wint_t key;
	bool bitmap[KEY_MAX] = {FALSE};

	for (ullong_t i = 0; i < ELEMENTS(bindings); ++i) {
		key = bindings[i].sym;

		if (bitmap[key])
			fprintf(stderr, "key collision! [%s]\n", keyname(key));
		else
			bitmap[key] = TRUE;
	}
}

static void usage(void)
{
	fprintf(stdout,
		"%s: nnn [OPTIONS] [PATH]\n\n"
		"The unorthodox terminal file manager.\n\n"
		"positional args:\n"
		"  PATH   start dir/file [default: .]\n\n"
		"optional args:\n"
#ifndef NOFIFO
		" -a      auto NNN_FIFO\n"
#endif
		" -A      no dir auto-enter during filter\n"
		" -b key  open bookmark key (trumps -s/S)\n"
		" -B      use bsdtar for archives\n"
		" -c      cli-only NNN_OPENER (trumps -e)\n"
		" -C      8-color scheme\n"
		" -d      detail mode\n"
		" -D      dirs in context color\n"
		" -e      text in $VISUAL/$EDITOR/vi\n"
		" -E      internal edits in EDITOR\n"
		" -f      use history file\n"
#ifndef NOFIFO
		" -F val  fifo mode [0:preview 1:explore]\n"
#endif
		" -g      regex filters\n"
		" -G      git status column (runs git)\n"
		" -H      show hidden files\n"
		" -i      show current file info\n"
		" -I      no directory sizes in detail\n"
		" -J      no auto-advance on selection\n"
		" -k      hide the time of day (HH:MM) in timestamps\n"
		" -K      detect key collision and exit\n"
		" -l val  set scroll lines\n"
		" -m      no permissions in detail\n"
		" -n      type-to-nav mode\n"
#ifndef NORL
		" -N      use native prompt\n"
#endif
		" -o      open files only on Enter\n"
		" -p file selection file [-:stdout]\n"
		" -P key  run plugin key\n"
		" -Q      no quit confirmation\n"
		" -r      use advcpmv patched cp, mv\n"
		" -R      no rollover at edges\n"
#ifndef NOSSN
		" -s name load session by name\n"
		" -S      persistent session\n"
#endif
		" -t secs timeout to lock\n"
		" -T key  sort order [a/d/e/r/s/t/v/w]\n"
		" -u      use selection (no prompt)\n"
#ifndef NOUG
		" -U      show user and group\n"
#endif
		" -V      show version\n"
#ifndef NOX11
		" -x      notis, selection sync, xterm title\n"
#endif
		" -y      compact timestamps (DD MMM HH:MM)\n"
		" -Y      compact timestamps (MMM DD HH:MM)\n"
		" -Z      as -y, DDD HH:MM for today's files\n"
		" -z      in order fuzzy filters\n"
		" -0      null separator in picker mode\n"
		" -h      show help\n\n"
		"v%s\n%s\n", __func__, VERSION, GENERAL_INFO);
}

static bool setup_config(void)
{
	size_t r, len;
	char *xdgcfg = getenv("XDG_CONFIG_HOME");
	bool xdg = FALSE;

	/* Set up configuration file paths */
	if (xdgcfg && xdgcfg[0]) {
		DPRINTF_S(xdgcfg);
		if (tilde_is_home(xdgcfg)) {
			r = xstrsncpy(g_buf, home, PATH_MAX);
			xstrsncpy(g_buf + r - 1, xdgcfg + 1, PATH_MAX - r);
			xdgcfg = g_buf;
			DPRINTF_S(xdgcfg);
		}

		if (!xdiraccess(xdgcfg)) {
			xerror();
			return FALSE;
		}

		len = xstrlen(xdgcfg) + xstrlen("/nnn/bookmarks") + 1;
		xdg = TRUE;
	}

	if (!xdg)
		len = xstrlen(home) + xstrlen("/.config/nnn/bookmarks") + 1;

	cfgpath = malloc(len);
	plgpath = malloc(len);
	if (!cfgpath || !plgpath) {
		xerror();
		return FALSE;
	}

	if (xdg) {
		xstrsncpy(cfgpath, xdgcfg, len);
		r = len - xstrlen("/nnn/bookmarks");
	} else {
		r = xstrsncpy(cfgpath, home, len);

		/* Create ~/.config */
		xstrsncpy(cfgpath + r - 1, "/.config", len - r);
		DPRINTF_S(cfgpath);
		r += 8; /* length of "/.config" */
	}

	/* Create ~/.config/nnn */
	xstrsncpy(cfgpath + r - 1, "/nnn", len - r);
	DPRINTF_S(cfgpath);

	if (!xmktree(cfgpath, TRUE, TRUE)) {
		DPRINTF_S(cfgpath);
		xerror();
		return FALSE;
	}

	/* Create bookmarks, sessions, mounts and plugins directories */
	for (r = 0; r < ELEMENTS(toks); ++r) {
		mkpath(cfgpath, toks[r], plgpath);
		/* The dirs are created on first run, check if they already exist */
		if (!xmktree(plgpath, TRUE, FALSE)) {
			DPRINTF_S(toks[r]);
			xerror();
			return FALSE;
		}
	}

	/* Set selection file path */
	if (!g_state.picker) {
		char *env_sel = xgetenv(env_cfg[NNN_SEL], NULL);

		selpath = env_sel ? xstrdup(env_sel)
				  : malloc(len + 3); /* Length of "/.config/nnn/.selection" */

		if (!selpath) {
			xerror();
			return FALSE;
		}

		if (!env_sel) {
			r = xstrsncpy(selpath, cfgpath, len + 3);
			xstrsncpy(selpath + r - 1, "/.selection", 12);
			DPRINTF_S(selpath);
		}
	}

	return TRUE;
}

static bool set_tmp_path(void)
{
	char *tmp = "/tmp";
	char *path = xdiraccess(tmp) ? tmp : getenv("TMPDIR");

	if (!path) {
		msg("set TMPDIR");
		return FALSE;
	}

	tmpfplen = (uchar_t)xstrsncpy(g_tmpfpath, path, TMP_LEN_MAX);
	DPRINTF_S(g_tmpfpath);
	DPRINTF_U(tmpfplen);

	return TRUE;
}

static void cleanup(void)
{
#ifndef NOX11
	if (cfg.x11 && !g_state.picker) {
		printf("\033[23;0t"); /* reset terminal window title */
		fflush(stdout);
	}
#endif
	free(git_statuses.statuses);
	free_git_tracked();
	free(selpath);
	free(plgpath);
	free(cfgpath);
	free(initpath);
	free(bmstr);
	free(pluginstr);
	free(listroot);
	free(ihashbmp);
	free(dir_dispatched_bmp);
	free(bookmark);
	free(plug);
	free(previewer);
	free(env_optbuf);
	if (lastcmdpos != INVALID_POS)
		for (uchar_t pos = 0; pos <= lastcmdpos; ++pos)
			free(cmd_hist[pos]);
#ifndef NOFIFO
	if (g_state.autofifo)
		unlink(fifopath);
#endif
	if (g_state.pluginit)
		unlink(g_pipepath);
#ifdef DEBUG
	disabledbg();
#endif
}

struct optstate {
	char *arg;
	const char *pickfile;
	int sort;
	int pkey; /* Plugin key */
	bool hist_file;
	bool sepnul;
};

/* Returns -1 to continue, else the exit code */
static int parse_opts(int argc, char *argv[], struct optstate *st)
{
	int opt;

#ifdef BSD_KQUEUE
	optind = 1;
	optreset = 1;
#else
	optind = 0; /* Full re-initialization (glibc, musl) */
#endif

	while ((opt = getopt(argc, argv, "aAb:BcCdDeEfF:gGHiIJkKl:mnNop:P:QrRs:St:T:uUVxyYzZ0h")) != -1) {
		switch (opt) {
#ifndef NOFIFO
		case 'a':
			g_state.autofifo = 1;
			break;
#endif
		case 'A':
			cfg.autoenter = 0;
			break;
		case 'b':
			st->arg = optarg;
			break;
		case 'B':
			g_state.usebsdtar = 1;
			break;
		case 'c':
			cfg.cliopener = 1;
			break;
		case 'C':
			g_state.oldcolor = 1;
			break;
		case 'd':
			cfg.showdetail = 1;
			break;
		case 'D':
			g_state.dirctx = 1;
			break;
		case 'e':
			cfg.useeditor = 1;
			break;
		case 'E':
			cfg.waitedit = 1;
			break;
		case 'f':
			st->hist_file = TRUE;
			break;
#ifndef NOFIFO
		case 'F': {
			int mode = atoi(optarg);

			if ((mode < 0) || (mode > 1))
				return EXIT_FAILURE;
			g_state.fifomode = mode;
			break;
		}
#endif
		case 'g':
		case 'z':
			cfg.regex = (opt == 'g');
			cfg.fuzzy = (opt == 'z');
			filterfn = cfg.regex ? &visible_re : &visible_fuzzy;
			break;
		case 'G':
			cfg.normalgit = 1;
			break;
		case 'H':
			cfg.showhidden = 1;
			break;
		case 'i':
			cfg.fileinfo = 1;
			break;
		case 'I':
			cfg.nodirsize = 1;
			break;
		case 'J':
			g_state.stayonsel = 1;
			break;
		case 'k':
			cfg.noclock = 1;
			break;
		case 'K':
			check_key_collision();
			return EXIT_SUCCESS;
#ifndef NOMOUSE
#if NCURSES_MOUSE_VERSION > 1
		case 'l':
			scroll_lines = atoi(optarg);
			break;
#endif
#endif
		case 'm':
			cfg.noperms = 1;
			break;
		case 'n':
			cfg.filtermode = 1;
			break;
#ifndef NORL
		case 'N':
			g_state.xprompt = 1;
			break;
#endif
		case 'o':
			cfg.nonavopen = 1;
			break;
		case 'p':
			g_state.picker = 1;
			st->pickfile = optarg;
			break;
		case 'P':
			if (!optarg[1])
				st->pkey = (uchar_t)optarg[0];
			break;
		case 'Q':
			g_state.forcequit = 1;
			break;
		case 'r':
#ifdef __linux__
			memcpy(cp, PROGRESS_CP, sizeof PROGRESS_CP);
			memcpy(mv, PROGRESS_MV, sizeof PROGRESS_MV);
#endif
			break;
		case 'R':
			cfg.rollover = 0;
			break;
#ifndef NOSSN
		case 's':
			xstrsncpy(curssn, optarg, NAME_MAX);
			break;
		case 'S':
			g_state.prstssn = 1;
			if (!curssn[0]) /* Support named persistent sessions */
				curssn[0] = '@';
			break;
#endif
		case 't':
			idletimeout = atoi(optarg);
			break;
		case 'T':
			st->sort = (uchar_t)optarg[0];
			break;
		case 'u':
			cfg.prefersel = 1;
			break;
		case 'U':
			g_state.uidgid = 1;
			break;
		case 'V':
			fprintf(stdout, "%s\n", VERSION);
			return EXIT_SUCCESS;
		case 'x':
			cfg.x11 = 1;
			break;
		case 'y':
			cfg.compacttime = 1;
			cfg.ustime = 0;
			cfg.todaytime = 0;
			break;
		case 'Y':
			cfg.compacttime = 1;
			cfg.ustime = 1;
			cfg.todaytime = 0;
			break;
		case 'Z':
			cfg.compacttime = 1;
			cfg.ustime = 0;
			cfg.todaytime = 1;
			break;
		case '0':
			st->sepnul = TRUE;
			break;
		case 'h':
			usage();
			return EXIT_SUCCESS;
		default:
			usage();
			return EXIT_FAILURE;
		}
	}

	return -1;
}

/* Split NNN_OPTS into argv tokens; a leading '-' is added to the first if missing */
static int parse_env_opts(const char *env_opts, struct optstate *st)
{
	size_t len = xstrlen(env_opts);
	char *buf = malloc(len + 2);
	char **av = malloc(sizeof(char *) * (len + 2));
	int ac = 1, ret;

	if (!buf || !av) {
		free(buf);
		free(av);
		xerror();
		return EXIT_FAILURE;
	}

	env_optbuf = buf; /* st->arg and st->pickfile may point into it */
	char *p = buf;

	av[0] = "nnn";
	for (const char *s = env_opts; *s;) {
		while (*s && ISSPACE(*s))
			++s;
		if (!*s)
			break;

		av[ac++] = p;
		if (ac == 2 && *s != '-')
			*p++ = '-';
		while (*s && !ISSPACE(*s))
			*p++ = *s++;
		*p++ = '\0';
	}
	av[ac] = NULL;

	ret = ac > 1 ? parse_opts(ac, av, st) : -1;

	/* getopt moves non-option words to the end, optind then points at the first */
	if (ret == -1 && optind < ac) {
		fprintf(stderr, "nnn: NNN_OPTS: unexpected '%s'\n", av[optind]);
		ret = EXIT_FAILURE;
	}

	free(av);
	return ret;
}

int main(int argc, char *argv[])
{
	char *arg = NULL;
	int fd, ret, opt;
	struct optstate ost = {0};

#ifdef __APPLE__
	if (argc > 8 && !strcmp(argv[1], KITTY_IMAGE_ARG))
		return kitty_image(argc - 2, argv + 2);
#endif

#ifndef NOMOUSE
	mmask_t mask;
	char *middle_click_env = xgetenv(env_cfg[NNN_MCLICK], "\0");

	middle_click_key = ((middle_click_env[0] == '^') && middle_click_env[1])
			    ? CONTROL(middle_click_env[1])
			    : (uchar_t)middle_click_env[0];
#endif

	const char * const env_opts = xgetenv(env_cfg[NNN_OPTS], NULL);

	/* NNN_OPTS first, so that program options override it */
	if (env_opts && (ret = parse_env_opts(env_opts, &ost)) != -1)
		return ret;
	if ((ret = parse_opts(argc, argv, &ost)) != -1)
		return ret;

	/* Only touch the final -p destination, after command line overrides. */
	if (ost.pickfile && strcmp(ost.pickfile, "-") != 0) {
		fd = open(ost.pickfile, O_WRONLY | O_CREAT, 0600);
		if (fd == -1) {
			xerror();
			return EXIT_FAILURE;
		}

		close(fd);
		selpath = abspath(ost.pickfile, NULL, NULL);
		if (!selpath) {
			xerror();
			return EXIT_FAILURE;
		}

		unlink(selpath);
	}

	arg = ost.arg;
	int sort = ost.sort, pkey = ost.pkey;
	bool hist_file = ost.hist_file, sepnul = ost.sepnul;

#ifdef DEBUG
	enabledbg();
	DPRINTF_S(VERSION);
#endif

	devnullfd = open("/dev/null", O_RDWR | O_CLOEXEC);
	if (devnullfd < 0) {
		xerror();
		return EXIT_FAILURE;
	}

	/* Prefix for temporary files */
	if (!set_tmp_path())
		return EXIT_FAILURE;

	atexit(cleanup);

	/* Check if we are in path list mode */
	if (!isatty(STDIN_FILENO)) {
		/* This is the same as listpath */
		initpath = load_input(STDIN_FILENO, NULL);
		if (!initpath)
			return EXIT_FAILURE;

		/* We return to tty */
		if (!isatty(STDOUT_FILENO)) {
			fd = open(ctermid(NULL), O_RDONLY, 0400);
			if (fd != -1) {
				dup2(fd, STDIN_FILENO);
				close(fd);
			}
		} else
			dup2(STDOUT_FILENO, STDIN_FILENO);

#ifndef NOSSN
		if (curssn[0])
			curssn[0] = '\0';
#endif
	}

	home = getenv("HOME");
	if (!home) {
		msg("set HOME");
		return EXIT_FAILURE;
	}
	DPRINTF_S(home);
	homelen = (ushort_t)xstrlen(home);

	if (!setup_config())
		return EXIT_FAILURE;

	/* Get custom opener, if set */
	opener = xgetenv(env_cfg[NNN_OPENER], utils[UTIL_OPENER]);
	DPRINTF_S(opener);

	/* Parse bookmarks string */
	if (!parsekvpair(&bookmark, &bmstr, NNN_BMS, &maxbm)) {
		msg(env_cfg[NNN_BMS]);
		return EXIT_FAILURE;
	}

	/* Parse order string */
	if (!parsekvpair(&order, &orderstr, NNN_ORDER, &maxorder)) {
		msg(env_cfg[NNN_ORDER]);
		return EXIT_FAILURE;
	}

	if (!initpath) {
		if (arg) { /* Open a bookmark directly */
			if (!arg[1]) /* Bookmarks keys are single char */
				initpath = get_kv_val(bookmark, NULL, *arg, maxbm, NNN_BMS);

			if (!initpath) {
				msg(messages[MSG_INVALID_KEY]);
				return EXIT_FAILURE;
			}

#ifndef NOSSN
			if (curssn[0])
				curssn[0] = '\0';
#endif
		} else if (argc == optind) {
			/* Start in the current directory */
			char *startpath = getenv("PWD");

			initpath = (startpath && *startpath) ? xstrdup(startpath) : getcwd(NULL, 0); // NOLINT
			if (!initpath)
				initpath = "/";
		} else { /* Open a file */
			arg = argv[optind];
			DPRINTF_S(arg);
			size_t len = xstrlen(arg);

			if (len > 7 && is_prefix(arg, "file://", 7)) {
				arg = arg + 7;
				len -= 7;
			}
			initpath = abspath(arg, NULL, NULL);
			DPRINTF_S(initpath);
			if (!initpath) {
				xerror();
				return EXIT_FAILURE;
			}

			/* If the file is hidden, enable hidden option */
			if (*xbasename(initpath) == '.')
				cfg.showhidden = 1;

			/*
			 * If nnn is set as the file manager, applications may try to open
			 * files by invoking nnn. In that case pass the file path to the
			 * desktop opener and exit.
			 */
			struct stat sb;

			if (stat(initpath, &sb) == -1) {
				bool dir = (arg[len - 1] == '/');

				if (!dir) {
					arg = xbasename(initpath);
					initpath = xdirname(initpath);

					pkey = CREATE_NEW_KEY; /* Override plugin key */
					g_state.initfile = 1;
				}
				if (dir || (arg != initpath)) { /* We have a directory */
					if (!xdiraccess(initpath) && !xmktree(initpath, TRUE, TRUE)) {
						xerror(); /* Fail if directory cannot be created */
						return EXIT_FAILURE;
					}
					if (!dir) /* Restore the complete path */
						*--arg = '/';
				}
			} else if (!S_ISDIR(sb.st_mode))
				g_state.initfile = 1;

#ifndef NOSSN
			if (curssn[0])
				curssn[0] = '\0';
#endif
		}
	}

	/* Set archive handling (enveditor used as tmp var) */
	enveditor = getenv(env_cfg[NNN_ARCHIVE]);
#ifdef PCRE2
	if (setfilter(&archive_pcre2, (enveditor ? enveditor : patterns[P_ARCHIVE]))) {
#else
	if (setfilter(&archive_re, (enveditor ? enveditor : patterns[P_ARCHIVE]))) {
#endif
		msg(messages[MSG_INVALID_REG]);
		return EXIT_FAILURE;
	}

	/* An all-CLI opener overrides option -e) */
	if (cfg.cliopener)
		cfg.useeditor = 0;

	/* Get VISUAL/EDITOR */
	enveditor = xgetenv(envs[ENV_EDITOR], utils[UTIL_VI]);
	editor = xgetenv(envs[ENV_VISUAL], enveditor);
	DPRINTF_S(getenv(envs[ENV_VISUAL]));
	DPRINTF_S(getenv(envs[ENV_EDITOR]));
	DPRINTF_S(editor);

	/* Get PAGER */
	pager = xgetenv(envs[ENV_PAGER], utils[UTIL_LESS]);
	DPRINTF_S(pager);

	/* Get SHELL */
	shell = xgetenv(envs[ENV_SHELL], utils[UTIL_SH]);
	DPRINTF_S(shell);
	snprintf(shprompt, sizeof shprompt, "%s" PROMPT_MARK, xbasename(shell));

	DPRINTF_S(getenv("PWD"));

#ifndef NOFIFO
	/* Create fifo */
	if (g_state.autofifo) {
		g_tmpfpath[tmpfplen - 1] = '\0';

		size_t r = mkpath(g_tmpfpath, "nnn-fifo.", g_buf);

		xstrsncpy(g_buf + r - 1, xitoa(getpid()), PATH_MAX - r);
		setenv("NNN_FIFO", g_buf, TRUE);
	}

#ifdef NERD
	if (xgetenv("NNN_PILL", "1")[0] == '0')
		pill = FALSE;
#endif

	/* NNN_STATUS: f sort/filter, t time, s size, p perms, o owner, n name; unknown/repeated letters are ignored */
	{
		const char *st = xgetenv("NNN_STATUS", "");
		int k = 0;

		for (; *st && k < (int)sizeof(statusorder) - 1; st++)
			if (strchr(STATUS_DEFAULT, *st) && !memchr(statusorder, *st, k))
				statusorder[k++] = *st;
		if (k)
			statusorder[k] = '\0';
		else
			xstrsncpy(statusorder, STATUS_DEFAULT, sizeof(statusorder));
	}

	gitbranch_on = xgetenv("NNN_GITBRANCH", "1")[0] != '0';
	if (xgetenv("NNN_ARCHIVELIST", "1")[0] == '0')
		archiveflags = F_MULTI | F_NOTRACE | F_NOSTDIN;
	gitdim = strcmp(xgetenv("NNN_GITIGNORE", ""), "mark") != 0;

	hovermark = xgetenv("NNN_HOVERMARK", "")[0] != '0';

	{
		const char *young = xgetenv("NNN_YOUNG", "");

		if (!strcmp(young, "reverse"))
			youngstyle = YOUNG_REVERSE;
		else if (!strcmp(young, "pill"))
			youngstyle = YOUNG_PILL;
		else if (!strcmp(young, "none"))
			youngstyle = YOUNG_NONE;
#ifdef NERD
		else if (!strcmp(young, "icon"))
			youngstyle = YOUNG_ICON;
#endif
	}

	fifopath = xgetenv("NNN_FIFO", NULL);
	if (fifopath) {
		struct stat sb;

		if (mkfifo(fifopath, 0600) != 0 && errno != EEXIST) {
			xerror();
			return EXIT_FAILURE;
		}
		if (lstat(fifopath, &sb) != 0) {
			xerror();
			return EXIT_FAILURE;
		}
		if (!S_ISFIFO(sb.st_mode)) {
			errno = EINVAL;
			xerror();
			return EXIT_FAILURE;
		}
		if (access(fifopath, W_OK) != 0) {
			xerror();
			return EXIT_FAILURE;
		}

		sigaction(SIGPIPE, &(struct sigaction){.sa_handler = SIG_IGN}, NULL);
	}
#endif

#ifdef LINUX_INOTIFY
	/* Initialize inotify */
	/* Not fatal: kernels without inotify (e.g. iSH) just lose live directory updates */
	inotify_fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
#elif defined(BSD_KQUEUE)
	kq = kqueue();
	if (kq < 0) {
		xerror();
		return EXIT_FAILURE;
	}
#elif defined(HAIKU_NM)
	haiku_hnd = haiku_init_nm();
	if (!haiku_hnd) {
		xerror();
		return EXIT_FAILURE;
	}
#endif

	/* Configure trash preference */
	trashcmd = getenv(env_cfg[NNN_TRASH]);
	if (trashcmd) {
		if ((trashcmd[0] == '1') && (trashcmd[1] == '\0'))
			trashcmd = utils[UTIL_TRASH_CLI];
		else if ((trashcmd[0] == '2') && (trashcmd[1] == '\0'))
			trashcmd = utils[UTIL_GIO_TRASH];
		else if ((trashcmd[0] == '0') && (trashcmd[1] == '\0'))
			trashcmd = NULL;
	}
#ifdef __APPLE__
	else if (access("/usr/bin/trash", X_OK) == 0)
		trashcmd = "/usr/bin/trash";
#endif

	/* Ignore/handle certain signals */
	struct sigaction act = {.sa_handler = sigint_handler};

	if (sigaction(SIGINT, &act, NULL) < 0) {
		xerror();
		return EXIT_FAILURE;
	}

	act.sa_handler = clean_exit_sighandler;

	if (sigaction(SIGTERM, &act, NULL) < 0 || sigaction(SIGHUP, &act, NULL) < 0) {
		xerror();
		return EXIT_FAILURE;
	}

	act.sa_handler = SIG_IGN;

	if (sigaction(SIGQUIT, &act, NULL) < 0) {
		xerror();
		return EXIT_FAILURE;
	}

#ifndef NOLC
	/* Set locale */
	setlocale(LC_COLLATE, "");
	setlocale(LC_CTYPE, "");
#ifdef PCRE2
	pcre2_maketables(NULL);
#endif
#endif

#ifndef NORL
#if RL_READLINE_VERSION >= 0x0603
	/* readline would overwrite the WINCH signal hook */
	rl_change_environment = 0;
#endif
	/* Bind TAB to cycling */
	rl_variable_bind("completion-ignore-case", "on");
#ifdef __linux__
	rl_bind_key('\t', rl_menu_complete);
#else
	rl_bind_key('\t', rl_complete);
#endif
#endif

	/* Keep the history file management separate for readline and
	 * native even if xprompt is set. The file location is the same.
	 */
	if (hist_file) {
		mkpath(cfgpath, ".history", g_buf);
#ifndef NORL
		read_history(g_buf);
#else
		xread_history(g_buf);
#endif
	}

#ifndef NOX11
	if (cfg.x11 && !g_state.picker) {
		/* Save terminal window title */
		printf("\033[22;0t");
		fflush(stdout);
		gethostname(hostname, sizeof(hostname));
		hostname[sizeof(hostname) - 1] = '\0';
	}
#endif

#ifndef NOMOUSE
	if (!initcurses(&mask))
#else
	if (!initcurses(NULL))
#endif
		return EXIT_FAILURE;

	if (sort)
		set_sort_flags(sort);

	opt = browse(initpath, pkey);

#ifndef NOSSN
	if (curssn[0] && g_state.prstssn)
		save_session(curssn, NULL);
#endif

#ifndef NOMOUSE
	mousemask(mask, NULL);
#endif

	exitcurses();

#ifndef NORL
	if (hist_file && !(g_state.picker || g_state.xprompt)) {
		mkpath(cfgpath, ".history", g_buf);
		write_history(g_buf);
	}
#else
	if (hist_file)
	{
		mkpath(cfgpath, ".history", g_buf);
		xwrite_history(g_buf);
	}
#endif

	if (g_state.picker) {
		if (selbufpos) {
			fd = selpath ? open(selpath, O_WRONLY | O_CREAT | O_TRUNC, 0600) : STDOUT_FILENO;
			if ((fd == -1) || (seltofile(fd, NULL, sepnul ? "\0" : NEWLINE) != (size_t)(selbufpos)))
				xerror();

			if (fd > 1)
				close(fd);
		}
	} else if (selpath)
		unlink(selpath);

	/* Remove tmp dir in list mode */
	rmlistpath();

	/* Free the regex */
#ifdef PCRE2
	pcre2_code_free(archive_pcre2);
#else
	regfree(&archive_re);
#endif

	/* Free the selection buffer */
	free(pselbuf);

#ifdef LINUX_INOTIFY
	/* Shutdown inotify */
	if (inotify_wd >= 0)
		inotify_rm_watch(inotify_fd, inotify_wd);
	close(inotify_fd);
#elif defined(BSD_KQUEUE)
	if (event_fd >= 0)
		close(event_fd);
	close(kq);
#elif defined(HAIKU_NM)
	haiku_close_nm(haiku_hnd);
#endif

#ifndef NOFIFO
	if (!g_state.fifomode)
		notify_fifo(FALSE);
	if (fifofd != -1)
		close(fifofd);
#endif

	return opt;
}

#ifdef NERD
/* Keep last: term.h defines macros that clash with identifiers above */
#include <term.h>

/* Colour 255 as background becomes 48;5;256; no longer than the xterm-256color setab it overwrites */
static const char setab256[] = "\033[%?%p1%{255}%=%t48;5;256%e48;5;%p1%d%;m";

static void at256_setup(void)
{
	const char *prog = getenv("LC_TERM_PROGRAM"), *os = getenv("LC_OS");
	struct utsname un;
	int major;

	if (!prog || !os) { /* not forwarded over ssh: use the local terminal */
		prog = getenv("TERM_PROGRAM");
		if (uname(&un) < 0)
			return;
		os = un.sysname;
		major = atoi(un.release);
	} else
		major = (strncmp(os, "Darwin ", 7) == 0) ? atoi(os + 7) : 99;

	if (!prog || strcmp(prog, "Apple_Terminal") != 0 || strncmp(os, "Darwin", 6) != 0 || major > 24)
		return;
	if (!cur_term || tigetnum("colors") < 256)
		return;

	/*
	 * Overwrite the string in place: assigning set_a_background has no effect with
	 * ncurses 6, whose output reads a private copy of the capability table.
	 */
	char *setab = tigetstr("setab");

	if (setab && setab != (char *)-1 && strlen(setab) >= sizeof(setab256) - 1) {
		memcpy(setab, setab256, sizeof(setab256));
		at256 = TRUE;
	}
}
#endif
