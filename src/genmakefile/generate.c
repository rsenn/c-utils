#include "generate.h"
#include "path.h"
#include "ansi.h"
#include "../../lib/debug.h"
#include "genmakefile.h"
#include "xc8.h"

strarray bins = {0}, progs = {0};
stralloc output_name = {0};

/**
 * @brief      Filter preprocessor tokens
 *
 * @param[in]  x     Token buffer
 * @param[in]  n     Token length
 *
 * @return     1 if matches USE_*, 0 otherwise
 */
static inline int
filter_pptoks(const void* x, size_t n) {
  return byte_equal(x, n > 4 ? 4 : n, "USE_");
}

/**
 * @brief      Adds a source path
 *
 * @param      s     Output set
 * @param[in]  path  Path string
 * @param[in]  psm   Path separator for makefile
 */
static void
add_srcpath(set_t* out, const char* path, char psm) {
  stralloc tmp;

  stralloc_init(&tmp);

  if(sources_dir.len && !stralloc_equals(&sources_dir, ".")) {
    stralloc_zero(&tmp);
    path_prefix_s(&sources_dir, path, &tmp, psm);
    set_addsa(out, &tmp);
    stralloc_free(&tmp);
  } else {
    set_adds(out, path);
  }

  stralloc_free(&tmp);
}

/**
 * @brief      Adds a source.
 *
 * @param      out     Output set
 * @param[in]  path  Path string
 * @param[in]  psm   Path separator for makefile
 */
static void
add_source(set_t* out, const char* path, char psm) {
  stralloc tmp;

  stralloc_init(&tmp);

  if(sources_dir.len && !stralloc_equals(&sources_dir, ".")) {
    stralloc_zero(&tmp);
    path_prefix_s(&sources_dir, path, &tmp, psm);
    set_addsa(out, &tmp);
  } else {
    set_adds(out, path);
  }

  stralloc_free(&tmp);
}

/**
 * @brief      Generates a rule for a specific name file
 *
 * @param      name    Output file (rule name)
 * @param      cmd     Command string
 *
 * @return     Rule
 */
target*
generate_single_rule(stralloc* name, stralloc* cmd) {
  target* rule;

  if((rule = rule_new_sa(name))) {
    set_init(&rule->prereq);

    if(cmd && !(rule->recipe.len && stralloc_equal(&rule->recipe, cmd))) {
      if(rule->recipe.len)
        stralloc_cats(&rule->recipe, "\n");

      stralloc_cat(&rule->recipe, cmd);
    }
  }

  return rule;
}

/**
 * @brief      Generate clean rule which removes all target outputs
 *
 * @param      psm   Path separator for makefile
 */
void
generate_clean_rule(char psm) {
  target* clean = rule_get("clean");
  MAP_PAIR_T t;
  char* arg;
  size_t cmdoffs, lineoffs = 0;
  stralloc fn;
  strlist delete_args;

  stralloc_init(&fn);
  strlist_init(&delete_args, '\0');

  if(commands.delete.len == 0)
    stralloc_copys(&commands.delete, cfg.sys.type == NTOS ? "DEL /F /Q" : "$(RM)");

  cmdoffs = commands.delete.len;

  MAP_FOREACH(rule_map, t) {
    target* rule = MAP_ITER_VALUE(t);
    const char* name = MAP_ITER_KEY(t);

    if(rule->phony)
      continue;

    if(name[str_chr(name, '%')]) {
      set_join(&rule->output, " ", &delete_args.sa);
      continue;
    }

    /* If the rule has prerequisites  and a recipe, it must be a producing
     * rule */

    if(set_size(&rule->prereq) && rule->recipe.s) {
      size_t bpos;

      if((MAP_ITER_KEY(t))[(bpos = str_rchr(MAP_ITER_KEY(t), '{'))]) {
        size_t epos = str_rchr(&(MAP_ITER_KEY(t))[bpos + 1], '}');

        stralloc_zero(&fn);
        stralloc_catb(&fn, &(MAP_ITER_KEY(t)[bpos + 1]), epos);
        stralloc_catc(&fn, psm);
        stralloc_cats(&fn, "*");
        stralloc_catb(&fn,
                      &(MAP_ITER_KEY(t)[bpos + 1 + epos + 1]),
                      str_chr(&(MAP_ITER_KEY(t)[bpos + 1 + epos + 1]), ':'));
        stralloc_nul(&fn);

        arg = fn.s;
      } else {
        stralloc_copys(&fn, name);

        /* If possible, transform file name into a wildcard pattern */
        arg = path_wildcard(&fn, "*");
      }

      /* DEL is handed to cmd.exe regardless of the make tool (even under
       * mingw32-make), and cmd.exe doesn't expand wildcards through
       * forward slashes -- force backslashes here independently of psm. */
      if(cfg.sys.type == NTOS) {
        stralloc_replacec(&fn, '/', '\\');
        arg = fn.s;
      }

      /* Add to deletion list */
      strlist_push_unique(&delete_args, arg);
    }
  }

  xc8_clean_args(&delete_args, psm);
  strlist_nul(&delete_args);

  strlist_foreach_s(&delete_args, arg) {
    if(commands.delete.len - lineoffs + str_len(arg) >= MAX_CMD_LEN) {
      stralloc_readyplus(&commands.delete, cmdoffs + 3);
      stralloc_catm_internal(&commands.delete, "\n\t", NULL);
      stralloc_catb(&commands.delete, commands.delete.s, cmdoffs);
      lineoffs = commands.delete.len;
    }

    stralloc_catc(&commands.delete, ' ');
    stralloc_cats(&commands.delete, arg);

    if(arg[str_chr(arg, '*')])
      lineoffs = -MAX_CMD_LEN;
  }

  stralloc_weak(&clean->recipe, &commands.delete);

  strlist_free(&delete_args);
  stralloc_free(&fn);
}

/**
 * @brief      Generates a rule which creates a directory
 *
 * @param      name   Directory path
 *
 * @return     Rule
 */
target*
generate_mkdir_rule(stralloc* name) {
  target* rule = 0;

  if(stralloc_length(name) && !stralloc_equals(name, "."))

    if((rule = rule_new_sa(name)))
      stralloc_weak(&rule->recipe, &commands.mkdir);

  return rule;
}

/**
 * @brief      Generate compile rule_map for every source file given
 *
 * @param      srcdir     source directory structure
 * @param      dir        source directory path
 * @param      shell      Is shell script
 * @param      batch      Is batch file
 * @param      batchmode  The batchmode
 * @param      psa        Path separator for arguments
 * @param      psm        Path separator for makfeile
 *
 * @return     Compile rule
 */
target*
generate_srcdir_compile_rules(
    sourcedir* srcdir, const char* dir, bool shell, bool batch, bool batchmode, char psa, char psm, array* objs_out) {
  sourcefile* src;
  target* rule = 0;
  stralloc target, source, srcpat, obj, defines;
  size_t len, tlen;
  strlist pptoks;
  const char* tok;
  set_iterator_t it;

  stralloc_init(&target);
  stralloc_init(&source);
  stralloc_init(&srcpat);
  stralloc_init(&obj);
  stralloc_init(&defines);
  strlist_init(&pptoks, '\0');

  path_output("%", &target, exts.obj, psa);
  tlen = target.len;

  set_foreach(&srcdir->pptoks, it, tok, len) if(filter_pptoks(tok, len)) strlist_pushb(&pptoks, tok, len);

#ifdef DEBUG_OUTPUT_
  buffer_puts(debug_buf, "pptoks: ");
  strlist_dump(debug_buf, &pptoks);
  buffer_flush(debug_buf);
#endif

  strlist_free(&pptoks);

  if(set_size(&srcdir->pptoks) > 0) {
    stralloc_copys(&defines, "DEFS +=");

    set_foreach(&srcdir->pptoks, it, tok, len) {
      if(filter_pptoks(tok, len)) {
        stralloc_cats(&defines, " -D");
        stralloc_catb(&defines, tok, len);
        stralloc_cats(&defines, "=1");
      }
    }
  }

  slist_foreach(srcdir->sources, src) {
    const char* ext = 0;
    bool is_gmake_pattern;

#ifdef DEBUG_OUTPUT
    debug_str("Adding source", src->name);
#endif

    if(!is_source(src->name) || is_include(src->name))
      continue;

    target.len = tlen;
    stralloc_zero(&source);
    path_prefix_s(&sources_dir, src->name, &source, psm);
    path_wildcard(&source, "%");
    stralloc_replacec(&source, psm == '/' ? '\\' : '/', psm);
    stralloc_zero(&srcpat);
    stralloc_cats(&srcpat, src->name);
    path_wildcard(&srcpat, "%");
    stralloc_replacec(&srcpat, psm == '/' ? '\\' : '/', psm);
    stralloc_zero(&obj);
    path_output(src->name, &obj, exts.obj, psa);

    is_gmake_pattern = str_start(tools.make, "g");

    if(is_gmake_pattern) {
      /* leave target as the bare "%.o" pattern -- the source path is
       * recorded as a prerequisite below, not baked into the rule name.
       * The rule_map lookup itself is keyed per source directory (see
       * below) so multiple library directories don't collide on one
       * shared "%.o" rule; only the printed name stays bare. */
    } else if((shell | batch) && batchmode) {
      stralloc_cats(&target, ": ");
      stralloc_cat(&target, &source);
    } else if(batchmode) {
      stralloc_zero(&target);
      stralloc_catm_internal(&target, "{", dir, "}", ext, "{", dirs.work.sa.s, "}", exts.obj, ":", NULL);
    } else {
    }

    /* the pattern-rule cases (is_gmake_pattern, or plain batchmode==0) share
     * one rule object across every file in the directory, so caching `rule`
     * across iterations is correct there -- but the (shell|batch)&&batchmode
     * branch above builds a target unique to *this* source file, so it must
     * re-look-up (or create) a fresh rule every iteration; reusing the first
     * file's `rule` there silently dropped every other file's recipe. */
    if(!rule || ((shell | batch) && batchmode && !is_gmake_pattern)) {
      if(is_gmake_pattern) {
        stralloc key;

        stralloc_init(&key);
        stralloc_copy(&key, &target);
        stralloc_catc(&key, '\1');
        stralloc_cats(&key, dir);

        rule = rule_get_sa(&key);

        if(rule) {
          free((void*)rule->name);
          rule->name = str_ndup(target.s, target.len);
        }

        stralloc_free(&key);
      } else {
        rule = rule_get_sa(&target);
      }

      /* one push per genuinely distinct rule this loop produces: the
       * pattern-rule cases only ever (re)enter this block on the first
       * file (see the `if(!rule || ...)` guard above), so they contribute
       * exactly one shared aggregate entry; the shell/batch-mode case
       * re-enters every iteration, contributing one entry per file -- both
       * match what generate_srcdir_lib_rule() needs to walk every compiled
       * file's own recipe via `rule->objs` (see output_script()). */
      if(objs_out && rule)
        array_catb(objs_out, &rule, sizeof(rule));
    }

    if(rule) {
      size_t p, e;
      char* x;

      stralloc_copy(&rule->vars.sa, &defines);

      if(rule->recipe.s == 0) {
        set_clear(&rule->output);
        set_clear(&rule->prereq);
      }

      set_addsa(&rule->output, &obj);
      add_srcpath(&rule->prereq, srcpat.s, psm);

      if(rule->recipe.s)
        continue;

      if((shell | batch) == 0 && batchmode) {
        stralloc_init(&rule->recipe);
        stralloc_copy(&rule->recipe, &commands.compile);
        stralloc_replaces(&rule->recipe, "-Fo", "-Fd");
        stralloc_replaces(&rule->recipe, "$@", dirs.work.sa.s);
        continue;
      }

      if(dirs.work.sa.len == 0 || stralloc_equals(&dirs.work.sa, ".")) {
        stralloc_copy(&rule->recipe, &commands.compile);
        x = stralloc_begin(&rule->recipe);
        p = e = stralloc_finds(&rule->recipe, "$@");

        while(p > 0 && !((x[p + 1] == '/' || x[p + 1] == '-') && x[p] == ' '))
          p--;

        e += 2;

        if(x[e] == '"')
          e++;

        stralloc_remove(&rule->recipe, p, e - p);
      } else {
        stralloc_weak(&rule->recipe, &commands.compile);
      }
    }
  }

  strlist_free(&pptoks);
  stralloc_free(&obj);
  stralloc_free(&source);
  stralloc_free(&srcpat);
  stralloc_free(&target);
  stralloc_free(&defines);

  return rule;
}

/**
 * @brief      Generate compile rule_map for every source file in srcdir
 *
 * @param      srcdir   source directory structure
 * @param      dir      Directory path
 * @param      fromext  The fromext
 * @param      toext    The toext
 * @param      cmd      Command
 * @param      psa      Path separator for arguments
 * @param      objs_out Every generated per-file compile rule, appended
 *                      (mirrors generate_srcdir_compile_rules()'s
 *                      objs_out, which generate_srcdir_lib_rule() needs
 *                      to give every compiled file its own recipe in
 *                      shell/batch-mode output instead of just the last
 *                      one processed)
 *
 * @return     Rule
 */
target*
generate_simple_compile_rules(sourcedir* srcdir,
                              const char* dir,
                              const char* fromext,
                              const char* toext,
                              stralloc* cmd,
                              char psa,
                              array* objs_out) {
  sourcefile* src;
  target* rule = 0;
  stralloc ppsrc, obj;

  stralloc_init(&ppsrc);
  stralloc_init(&obj);

#ifdef DEBUG_OUTPUT_
  buffer_putm_internal(debug_buf, "generate_simple_compile_rules '", dir, "' ", fromext, " ", toext, NULL);
  buffer_putnlflush(debug_buf);
#endif

  slist_foreach(srcdir->sources, src) {
    const char *base, *srcname = src->name;

    if(srcname == 0)
      continue;

    base = str_basename(srcname);

    if(!str_equal(base + str_rchr(base, '.'), fromext))
      continue;

    if(tools.preproc) {
      stralloc_zero(&obj);
      path_output(base, &obj, ".pp.c", psa);

      if((rule = rule_get_sa(&obj))) {
        add_source(&rule->prereq, src->name, psa);
        stralloc_copy(&rule->recipe, &commands.preprocess);
        ppsrc = obj;
        srcname = ppsrc.s;
      }
    }

    stralloc_init(&obj);
    path_output(base, &obj, toext, psa);

    if((rule = rule_get_sa(&obj))) {
      add_source(&rule->prereq, srcname, psa);

      if(rule->recipe.s == NULL) {
        stralloc_weak(&rule->recipe, cmd);
        array_catb(&srcdir->rule_map, &rule, sizeof(target*));

        if(objs_out)
          array_catb(objs_out, &rule, sizeof(target*));
      }
    }
  }

  stralloc_free(&obj);
  stralloc_free(&ppsrc);

  return rule;
}

/**
 * @brief      Generate library rule for source dir
 *
 * @param      srcdir     source directory structure
 * @param      name       library name
 * @param      shell      Is shell script
 * @param      batch      Is batch file
 * @param      batchmode  The batchmode
 * @param      psa        Path separator for arguments
 * @param      psm        Path separator for makefile
 *
 * @return     Rule
 */
target*
generate_srcdir_lib_rule(
    sourcedir* srcdir, const char* name, bool shell, bool batch, bool batchmode, char psa, char psm) {
  target *dep = 0, *rule;
  stralloc sa;
  array objs;

  array_init(&objs);
  stralloc_init(&sa);
  path_prefix_s(&dirs.work.sa, name, &sa, psm);
  stralloc_cats(&sa, exts.lib);

#ifdef DEBUG_OUTPUT_
  debug_str("generate_srcdir_lib_rule", name);
  debug_sa("generate_srcdir_lib_rule", &sa);
#endif

  if((str_start(tools.make, "g") || batchmode) && cfg.mach.arch != PIC) {
    buffer_putm_internal(buffer_2, "generate_srcdir_compile_rules: ", name, NULL);
    buffer_flush(buffer_2);
    dep = generate_srcdir_compile_rules(srcdir, name, shell, batch, batchmode, psa, psm, &objs);
  } else {
    dep = generate_simple_compile_rules(srcdir, name, exts.src, exts.obj, &commands.compile, psa, &objs);
  }

  if((rule = rule_get_sa(&sa))) {
    sourcefile* pfile;

    if(dep) {
      /* objs holds one target* per compiled source file in shell/batch
       * mode (each with its own recipe), or a single aggregate entry for
       * every other mode -- union all of their outputs into this archive
       * rule's own prereq list, and hand the whole set to `rule->objs` so
       * output_script() visits (and emits the recipe for) every one of
       * them, not just whichever file happened to be processed first. */
      target** tptr;

      array_foreach_t(&objs, tptr) { set_cat(&rule->prereq, &(*tptr)->output); }

      array_cat(&rule->objs, &objs);
    } else {
      slist_foreach(srcdir->sources, pfile) {

        if(pfile->name == NULL || !is_source(pfile->name))
          continue;

        if(is_include(pfile->name))
          continue;

        stralloc_zero(&sa);
        path_output(pfile->name, &sa, exts.obj, psa);
        set_addsa(&rule->prereq, &sa);
      }
    }

    stralloc_weak(&rule->recipe, &commands.lib);
  }

  array_reset(&objs);
  stralloc_free(&sa);

  return rule;
}

/**
 * @brief      Generates a source directory rule
 *
 * @param      srcdir       Source directory structure
 * @param[in]  batchmode
 * @param[in]  psm        Path separator for makefile
 */
void
generate_srcdir_rule(sourcedir* srcdir, bool batchmode, char psm) {
  sourcefile* src;
  target* rule = 0;
  stralloc mask;

  stralloc_init(&mask);

  slist_foreach(srcdir->sources, src) {
    const char* s;

#ifdef DEBUG_OUTPUT_
    debug_str("sourcefile", src->name);
#endif

    if(!is_source(src->name))
      continue;

    s = str_ndup(src->name, str_rchr(src->name, '.'));
    stralloc_zero(&mask);
    path_prefix_s(&dirs.work.sa, str_basename(s), &mask, psm);
    stralloc_cats(&mask, exts.obj);

    if(batchmode || str_start(tools.make, "g")) {
      stralloc_cats(&mask, ": ");
      stralloc_cats(&mask, src->name);
      path_wildcard(&mask, "%");
    }

    if((rule = rule_get_sa(&mask))) {
      set_adds(&rule->prereq, src->name);

      if(rule->recipe.s == 0)
        stralloc_weak(&rule->recipe, &commands.compile);
    }

    free((void*)s);
  }

  stralloc_free(&mask);
}

/**
 * @brief      Generate library rule_map for every source directory
 *
 * @param      shell      Is shell script
 * @param      batch      Is batch file
 * @param      batchmode  The batchmode
 * @param      psa        Path separator for arguments
 * @param      psm        Path separator for makfeile
 */
void
generate_lib_rules(bool shell, bool batch, bool batchmode, char psa, char psm) {
  MAP_PAIR_T t;
  target* all;
  stralloc inc, abspath;

  stralloc_init(&inc);
  stralloc_init(&abspath);

  all = rule_get("all");

  MAP_FOREACH(sourcedir_map, t) {
    target* rule;
    sourcedir* srcdir = *(sourcedir**)MAP_ITER_VALUE(t);
    const char* base = path_basename_s(MAP_ITER_KEY(t));
    sourcefile* pfile;
    bool has_main = false;

    if(str_equal(base, ".")) {
      stralloc_zero(&abspath);
      path_abs_sa(&abspath, MAP_ITER_KEY(t), str_len(MAP_ITER_KEY(t)));
      stralloc_nul(&abspath);
      base = path_basename_s(MAP_ITER_KEY(t));
    }

#ifdef DEBUG_OUTPUT_
    debug_str("srcdir", MAP_ITER_KEY(t));
    debug_str("base", base);
#endif

    if(strlist_contains(&build_as_lib, base) || base[0] == '.' || base[0] == '\0')
      continue;

    /* a directory holding a main() is a program directory, not a
     * library -- don't archive it (e.g. src/miditest.c must not
     * become src.a) */
    slist_foreach(srcdir->sources, pfile) {
      if(pfile->has_main) {
        has_main = true;
        break;
      }
    }

    if(has_main)
      continue;

    rule = generate_srcdir_lib_rule(srcdir, base, shell, batch, batchmode, psa, psm);

    /* no objects, e.g. only headers: librarians fail on an empty library */
    if(!set_size(&rule->prereq)) {
      rule->disabled = 1;
      continue;
    }

    set_adds(&link_libraries, rule->name);
    set_adds(&all->prereq, rule->name);
    array_catb(&srcdir->rule_map, &rule, sizeof(target*));
  }

  stralloc_free(&inc);
  stralloc_free(&abspath);
}

/* the base name of the image of the only program, NULL: named after its source */
static const char* link_override;

/**
 * @brief      Generates a rule for creating a program
 *
 * @param[in]  name      Rule name
 * @param[in]  psa       Path separator for arguments
 *
 * @return    Rule
 */
target*
generate_program_rule(const char* name, char psa, char psm, strarray* other_sources, set_t* main_dirs) {
  target *preprocess = 0, *compile = 0, *rule = 0, *all = 0;
  const char *x, *link_lib;
  set_t incs = SET(), deps = SET();
  strlist libs;
  stralloc dir, bin, ppsrc, obj;

  strlist_init(&libs, ' ');
  stralloc_init(&ppsrc);
  stralloc_init(&obj);
  stralloc_init(&dir);
  stralloc_init(&bin);

#ifdef DEBUG_OUTPUT_
  buffer_putm_internal(debug_buf, "[1]", GREEN256, "generate_program_rule(", NC, name, GREEN256, ") ", NC, 0);
  buffer_putnlflush(debug_buf);
  debug_str("generate_program_rule", name);
#endif

  path_dirname_s(name, &dir);

  if(tools.preproc)
    path_output(name, &ppsrc, exts.pps, psa);

  path_output(name, &obj, exts.obj, psa);

  if(tools.preproc && (preprocess = rule_get_sa(&ppsrc))) {
    add_source(&preprocess->prereq, name, psa);
    stralloc_weak(&preprocess->recipe, &commands.preprocess);
  }

  if((compile = rule_get_sa(&obj))) {
    add_source(&compile->prereq, name, psa);
    stralloc_weak(&compile->recipe, &commands.compile);
    // stralloc_zero(&compile->recipe);

#ifdef DEBUG_OUTPUT
    buffer_putm_internal(debug_buf,
                         "[2]",
                         GREEN256,
                         "generate_program_rule(",
                         NC,
                         name,
                         GREEN256,
                         ") ",
                         NC,
                         "\033[38;5;82mcompile rule" NC " '",
                         compile->name,
                         "' recipe '",
                         compile->recipe.s,
                         "'",
                         NULL);
    buffer_putnlflush(debug_buf);
#endif
  }

  stralloc_zero(&bin);

  {
    /* the program's linked binary is anchored under dirs.bin (dirs.obj
     * by default, unless -k/--bindir was given), never under dirs.obj
     * itself -- keep this in sync with generate_link_rules()'s
     * output_name rename and generate_module_rules()'s module output,
     * which are also linker outputs. */
    stralloc outname;

    stralloc_init(&outname);

    if(link_override) {
      /* the name of the image was given (-n, --program) */
      stralloc_cats(&outname, link_override);
    } else {
      stralloc_cats(&outname, path_basename_s(name));

      if(stralloc_endb(&outname, exts.src, 2))
        outname.len -= 2;
    }

    stralloc_nul(&outname);
    path_output_bin(outname.s, &bin, exts.bin, psa);
    stralloc_free(&outname);
  }

  all = rule_get("all");
  add_path_b(&all->prereq, bin.s, bin.len);

  if((rule = rule_get_sa(&bin))) {
    size_t n;
    set_iterator_t it;

    add_path_sa(&rule->prereq, &obj);

    if(other_sources) {
      char** sp;
      set_t linked_libdirs = SET();

      set_init(&linked_libdirs);

      strarray_foreach(other_sources, sp) {
        stralloc odir;
        bool same_dir, is_libdir;

        stralloc_init(&odir);
        path_dirname_s(*sp, &odir);

        same_dir = dir.len == odir.len && !byte_diff2(dir.s, dir.len, odir.s, odir.len);
        is_libdir = !main_dirs || !set_has_sa(main_dirs, &odir);

        /* pull in a non-main source if it's in this program's own
         * directory, or in a directory that contains no main() at all
         * (a shared library directory, e.g. lib/) */
        if(same_dir || is_libdir) {
          if(cmd_libs && is_libdir && !same_dir) {
            /* that directory was archived by generate_lib_rules() --
             * depend on the .a once instead of on each raw object */
            if(!set_has_sa(&linked_libdirs, &odir)) {
              stralloc libname;
              const char* base;

              stralloc_nul(&odir);
              base = path_basename_s(odir.s);

              stralloc_init(&libname);
              path_prefix_s(&dirs.work.sa, base, &libname, psm);
              stralloc_cats(&libname, exts.lib);

              add_path_sa(&rule->prereq, &libname);
              set_addsa(&linked_libdirs, &odir);

              stralloc_free(&libname);
            }
          } else {
            target* part;

            stralloc_zero(&obj);
            path_output(*sp, &obj, exts.obj, psa);
            add_path_sa(&rule->prereq, &obj);

            /* with libraries, generate_lib_rules() covers the other
             * directories only */
            if(same_dir && (part = rule_get_sa(&obj)) && part->recipe.s == NULL) {
              add_source(&part->prereq, *sp, psa);
              stralloc_weak(&part->recipe, &commands.compile);
            }
          }
        }

        stralloc_free(&odir);
      }

      set_free(&linked_libdirs);
    }

    stralloc_weak(&rule->recipe, &commands.link);
    stralloc_nul(&rule->recipe);

#ifdef DEBUG_OUTPUT
    buffer_putm_internal(debug_buf,
                         "[3]",
                         GREEN256,
                         "generate_program_rule(",
                         NC,
                         name,
                         GREEN256,
                         ") ",
                         NC,
                         "link rule" NC " '",
                         rule->name,
                         "' recipe '",
                         rule->recipe.s,
                         "'",
                         NULL);
    buffer_putnlflush(debug_buf);
#endif

    includes_to_libs(&incs, &libs);
    rule_list(&libs, &rule->deps);
    set_clear(&deps);
    rule_dep_list(rule, &deps);

    set_foreach(&link_libraries, it, link_lib, n) {
      target* lib = rule_find_b(link_lib, n);

      /* the program's own dependency on the libraries it actually uses
       * is set up above (by directory) -- this loop only needs to make
       * sure every generated library still gets built as part of "all" */
      add_path(&all->prereq, lib->name);
    }

    if(set_size(&deps))
      set_foreach(&deps, it, x, n) { set_add(&rule->prereq, x, n); }
  }

  strlist_free(&libs);
  stralloc_free(&ppsrc);
  stralloc_free(&bin);
  stralloc_free(&obj);
  stralloc_free(&dir);

  return rule;
}

/**
 * @brief      Generates linker rule_map
 *
 * @param[in]  psa   Path separator for arguments
 * @param[in]  psm   Path separator for makefile
 *
 * @return     Number of rule_map generated
 */
int
generate_link_rules(char psa, char psm) {
  stralloc oname;
  int num_main = 0, count = 0;
  target* link = 0;
  struct dnode* node;
  strarray mains = {0}, others = {0};
  set_t main_dirs = SET();
  char** pp;

#ifdef DEBUG_OUTPUT
  buffer_putm_internal(debug_buf, "[1]", GREEN256, "generate_link_rules(", NC, GREEN256, ") ", NC, 0);
  buffer_putnlflush(debug_buf);
#endif

  /* pass 1: classify sources with/without main(), and mark which
   * directories contain a main() (those are per-program, not shared) */
  dlist_foreach_down(&sources_list, node) {
    sourcefile* file = dlist_data(node, sourcefile*);
    char* filename = (char*)file->name;

#ifdef DEBUG_OUTPUT_
    buffer_putm_internal(debug_buf, "GEN_LINK_RULES file = ", filename, NULL);
    buffer_putnlflush(debug_buf);
#endif

    if(!is_source(filename))
      continue;

    if(main_present(filename)) {
      stralloc dir;

      stralloc_init(&dir);
      path_dirname_s(filename, &dir);
      set_addsa(&main_dirs, &dir);
      stralloc_free(&dir);

      strarray_push_unique(&mains, filename);
    } else if(!is_include(filename)) {
      strarray_push_unique(&others, filename);
    }
  }

  /* pass 2: one program+link rule per main, depending on its own
   * directory's objects plus every shared-library directory's objects */
  stralloc_init(&oname);

  if(strarray_size(&mains) == 1 && output_name.len) {
    stralloc_copy(&oname, &output_name);

    if(stralloc_endb(&oname, exts.bin, str_len(exts.bin)))
      oname.len -= str_len(exts.bin);

    stralloc_nul(&oname);
    link_override = oname.s;
  }

  strarray_foreach(&mains, pp) {
    const char* filename = *pp;
    target* rule = generate_program_rule(filename, psa, psm, &others, &main_dirs);

    if(!link && rule)
      link = rule;

    strarray_push_unique(&progs, filename);
    num_main++;
  }

  link_override = 0;
  stralloc_free(&oname);
  strarray_free(&mains);
  strarray_free(&others);
  set_free(&main_dirs);

  return count + num_main;
}

/**
 * @brief      Generate one -shared/-fPIC loadable-module rule per source
 *             file (`--create-module`): unlike `generate_link_rules()`,
 *             every source becomes its own module regardless of whether
 *             it has a `main()` -- a runtime-loaded module (e.g. a
 *             QuickJS native module with `js_init_module()`) normally
 *             doesn't -- and the output has no "lib" prefix (`fib.c` ->
 *             `fib.so`, not `libfib.so`), matching how such modules are
 *             actually named and `dlopen()`-ed.
 *
 * @param[in]  psa   Path separator for arguments
 * @param[in]  psm   Path separator for makefile
 *
 * @return     Number of module rules generated
 */
int
generate_module_rules(char psa, char psm) {
  int count = 0;
  struct dnode* node;
  target* all = rule_get("all");

  dlist_foreach_down(&sources_list, node) {
    sourcefile* file = dlist_data(node, sourcefile*);
    const char* filename = (char*)file->name;
    stralloc obj, mod, outname;
    target *compile, *rule;

    if(!is_source(filename) || is_include(filename))
      continue;

    stralloc_init(&obj);
    stralloc_init(&mod);
    stralloc_init(&outname);

    path_output(filename, &obj, exts.obj, psa);

    if((compile = rule_get_sa(&obj))) {
      add_source(&compile->prereq, filename, psa);
      stralloc_weak(&compile->recipe, &commands.compile);
    }

    stralloc_cats(&outname, path_basename_s(filename));

    if(stralloc_endb(&outname, exts.src, str_len(exts.src)))
      outname.len -= str_len(exts.src);

    stralloc_nul(&outname);
    path_output_bin(outname.s, &mod, exts.slib, psa);

    add_path_b(&all->prereq, mod.s, mod.len);

    if((rule = rule_get_sa(&mod))) {
      add_path_sa(&rule->prereq, &obj);
      stralloc_weak(&rule->recipe, &commands.link_module);
      stralloc_nul(&rule->recipe);
      count++;
    }

    stralloc_free(&obj);
    stralloc_free(&mod);
    stralloc_free(&outname);
  }

  return count;
}

/**
 * @brief      Generates installation rule
 *
 * @return     Rule
 */
target*
generate_install_rules(void) {
  MAP_PAIR_T t;
  target* inst = NULL;
  const char* v = 0;

  MAP_FOREACH(rule_map, t) {
    target* rule = MAP_ITER_VALUE(t);
    bool do_lib = inst_libs && (str_end(MAP_ITER_KEY(t), ".lib") || str_end(MAP_ITER_KEY(t), ".a") ||
                                MAP_ITER_KEY(t)[str_find(MAP_ITER_KEY(t), ".so")] || rule->recipe.s == commands.lib.s);
    bool do_bin = inst_bins && (str_end(MAP_ITER_KEY(t), ".dll") || str_end(MAP_ITER_KEY(t), ".exe") ||
                                rule->recipe.s == commands.link.s);

    if(!(do_lib || do_bin))
      continue;

    if(!inst) {
      inst = rule_get("install");

      stralloc_init(&inst->recipe);
      set_adds(&inst->prereq, "all");
    }

    if(!var_isset("prefix")) {
      var_set("prefix", "/usr");
      stralloc_catm_internal(&inst->recipe, newline, "\t$(INSTALL_DIR) $(DESTDIR)$(prefix)", NULL);

      if(!v) {
        v = var_set("INSTALL", "install")->value.sa.s;
        var_set("INSTALL_DIR", str_start(v, "install") ? "$(INSTALL) -d" : "mkdir");

        if(do_lib)
          var_set("INSTALL_DATA", str_start(v, "install") ? "$(INSTALL) -m 644" : "$(INSTALL)");
      }
    }

    if(do_bin) {
      if(!var_isset("bindir")) {
        var_set("bindir", "$(prefix)/bin");
        stralloc_catm_internal(&inst->recipe, newline, "\t$(INSTALL_DIR) $(DESTDIR)$(bindir)", NULL);
      }

      var_set("INSTALL_EXEC", str_start(v, "install") ? "$(INSTALL) -m 755" : "$(INSTALL)");
      stralloc_catm_internal(
          &inst->recipe, newline, "\t$(INSTALL_EXEC) ", MAP_ITER_KEY(t), " $(DESTDIR)$(bindir)", NULL);
    }

    if(do_lib) {
      if(!var_isset("libdir")) {
        var_set("libdir", "$(prefix)/lib");

        if(str_end(tools.compiler, "64"))
          var_push("libdir", "$(X64)");

        stralloc_catm_internal(&inst->recipe, newline, "\t$(INSTALL_DIR) $(DESTDIR)$(libdir)", NULL);
      }

      stralloc_catm_internal(
          &inst->recipe, newline, "\t$(INSTALL_DATA) ", MAP_ITER_KEY(t), " $(DESTDIR)$(libdir)", NULL);
    }
  }

  return inst;
}
