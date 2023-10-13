/* Copyright (C) 2023 The PARI group.

This file is part of the PARI-XEUS package.

PARI/GP is free software; you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation; either version 2 of the License, or (at your option) any later
version. It is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY WHATSOEVER.

Check the License for details. You should have received a copy of it, along
with the package; see the file 'COPYING'. If not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA. */

#include <string>
#include <vector>
#include <iostream>

#include "nlohmann/json.hpp"

#include "xeus/xinput.hpp"
#include "xeus/xinterpreter.hpp"
#include "xeus/xhelper.hpp"

#include "xeus-gp/xinterpreter.hpp"

#include <pari/pari.h>
#include <pari/paripriv.h>

#include <readline/readline.h>
#include <readline/history.h>

#define gp_get_ploth_default_sizes(S)                                  \
{ PARI_plot *_T = (PARI_plot *)S;                                      \
  GEN D = GP_DATA->plothsizes;                                         \
  if (D) switch(lg(D)) {                                               \
    case 5: if (D[4]) _T->vunit  = D[4];     /*FALL THROUGH*/          \
    case 4: if (D[3]) _T->hunit  = D[3];     /*FALL THROUGH*/          \
    case 3: if (D[2]) _T->height = D[2];     /*FALL THROUGH*/          \
    case 2: if (D[1]) _T->width  = D[1];                               \
  }                                                                    \
}

extern "C"
{
    static void *Cthis;
    static jmp_buf pari_xeus_env;

    void gp_err_recover(long numerr) { longjmp(pari_xeus_env, numerr); }

    void
    pari_xeus_help(const char *s)
    {
      const char *url = "https://pari.math.u-bordeaux.fr/dochtml";
    #if ((PARI_VERSION_CODE>>PARI_VERSION_SHIFT)&1)
      pari_err(e_MISC,"Help: %s/help-stable/%s",url,s);
    #else
      pari_err(e_MISC,"Help: %s/help/%s",url,s);
    #endif
    }

#if 1
    static GEN
    pari_base64(const char *s)
    {
      static const char *base64 =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
      long i, j, ls = strlen(s), lt = ((ls+2)/3)*4;
      long n = nchar2nlong(lt+1);
      GEN g = cgetg(1+n, t_STR);
      char *t = GSTR(g);
      g[n] = 0L;
      for(i=j=0; i < ls; i+=3, j+=4)
      {
        char s0 = s[i], s1 = i+1<ls ? s[i+1]: 0, s2 = i+2<ls ? s[i+2]: 0;
        t[j] = base64[(s0 & 0xfc) >> 2];
        t[j+1] = base64[((s0 & 0x3) << 4) + ((s1 & 0xf0) >> 4)];
        t[j+2] = i+1<ls ? base64[((s1 & 0xf) << 2) + ((s2 & 0xc0) >> 6)]: '=';
        t[j+3] = i+2<ls ? base64[s2 & 0x3f]: '=';
      }
      return g;
    }
    static void
    pari_xeus_draw(PARI_plot *T, GEN w, GEN x, GEN y)
    {
        pari_sp av = avma;
        nl::json pub_data, pub_metadata, pub_transcient;
        GEN svg  = pari_base64(rect2svg(w,x,y,NULL));
        (void) T;
        pub_data["text/html"] = stack_sprintf("<img src=\"data:image/svg+xml;charset=utf-8;base64,%Ps\">\n", svg);
        pub_metadata["image/text"] =  "PARI PLOT";
        pub_transcient["image/text"] =  "PARI/GP";
        ((xeus::xinterpreter*)Cthis)->display_data(pub_data,pub_metadata,pub_transcient);
        set_avma(av);
    }
#else
    static void
    pari_xeus_draw(PARI_plot *T, GEN w, GEN x, GEN y)
    {
        pari_xeus_draw2(T,w,x,y);
        pari_sp av = avma;
        nl::json pub_data, pub_metadata, pub_transcient;
        (void) T;
        pub_data["image/svg+xml"] =  rect2svg(w,x,y,NULL);
        pub_metadata["image/text"] =  "PARI PLOT";
        pub_transcient["image/text"] =  "PARI/GP";
        ((xeus::xinterpreter*)Cthis)->display_data(pub_data,pub_metadata,pub_transcient);
        set_avma(av);
    }
#endif
    static long plot_width, plot_height;
    static pari_rl_interface pari_rl;
    static void pari_init_rl(void)
    {
      pari_use_readline(pari_rl);
    }

    static void
    pari_xeus_get_plot(PARI_plot *T)
    {
      T->width   = plot_width;
      T->height  = plot_height;
      T->hunit   = 3;   //
      T->vunit   = 3;   //
      T->fwidth  = 9;   // font width
      T->fheight = 12;  //   and height
      gp_get_ploth_default_sizes(T);
      T->dwidth  = 0;   // display width
      T->dheight = 0;   //   and height
      T->draw = &pari_xeus_draw;
    }
    
    void
    pari_xeus_plot_init(long width, long height)
    {
      plot_width  = width;
      plot_height = height;
      pari_set_plot_engine(pari_xeus_get_plot);
    }
    static void xeus_out_putch(char c) 
    {
      const char s[2] = {c, 0};
      ((xeus::xinterpreter*)Cthis)->publish_stream("stdout", s);
    }
    static void xeus_out_puts(const char*s) 
    {
      ((xeus::xinterpreter*)Cthis)->publish_stream("stdout", s);
    }
    static void xeus_out_flush(void) {}
    static void xeus_err_putch(char c) 
    {
      const char s[2] = {c, 0};
      ((xeus::xinterpreter*)Cthis)->publish_stream("stderr", s);
    }
    static void xeus_err_puts(const char*s) 
    {
      ((xeus::xinterpreter*)Cthis)->publish_stream("stderr", s);
    }
    static void xeus_err_flush(void) {}
}

namespace nl = nlohmann;

namespace xeus_gp
{
    interpreter::interpreter()
    {
        xeus::register_interpreter(this);
    }

    nl::json interpreter::execute_request_impl(int execution_counter, // Typically the cell number
                                                      const  std::string & code, // Code to execute
                                                      bool silent,
                                                      bool /*store*/,
                                                      nl::json /*user_expressions*/,
                                                      bool /*allow_stdin*/)
    {
        nl::json pub_data;
        volatile int err = 0;
        volatile GEN z = gnil;
        volatile long t = 0, r = 0;
        volatile pari_sp av = avma;
	const char * str = code.c_str();
        struct gp_context rec;
        long er;
        gp_context_save(&rec);
        if ((er = setjmp(pari_xeus_env)))
        { /* recover: jump from error [ > 0 ] or allocatemem [ -1 ] */
          if (er > 0) 
            gp_context_restore(&rec);
          else
            gp_context_save(&rec);
          set_avma(av = pari_mainstack->top);
          parivstack_reset();
        }
        else
        {
          timer_start(GP_DATA->T);
          walltimer_start(GP_DATA->Tw);
          pari_set_last_newline(1);
          pari_CATCH(CATCH_ALL)
          {
            z = pari_err_last();
            err = 1;
          }  pari_TRY {
            z = gp_read_str_multiline(str, NULL);
          } pari_ENDCATCH;
        }
          pari_alarm(0);
          t = timer_delay(GP_DATA->T);
          r = walltimer_delay(GP_DATA->Tw);
          if (! pari_last_was_newline()) pari_putc('\n');
          if (t && GP_DATA->chrono)
          {
            if (pari_mt_nbthreads==1)
            {
              pari_puts("time = ");
              pari_puts(gp_format_time(t));
            }
            else
            {
              pari_puts("cpu time = ");
              pari_puts(gp_format_time(t));
              pari_puts(", real time = ");
              pari_puts(gp_format_time(r));
            }
            pari_puts(".\n");
          }
          if (GP_DATA->simplify) z = simplify_shallow(z);
          pari_add_hist(z, t, r);
          if (z == gnil)
            pub_data["text/plain"] = "";
          else
            pub_data["text/plain"] = GSTR(GENtoGENstr(z));
          // If silent is set to true, do not publish anything!
          // Otherwise:
        // Publish the execution result
        if (!silent)
        {
          if (err == 0)
            publish_execution_result(execution_counter, std::move(pub_data), nl::json::object());
          else if (typ(z)==t_ERROR)
            publish_execution_error("Error",pari_err2str(z),{});
        }
        // You can also use this method for publishing errors to the client, if the code
        // failed to execute
        // publish_execution_error(error_name, error_value, error_traceback);
        // publish_execution_error("TypeError", "123", {"!@#$", "*(*"});


        // Use Helpers that create replies to the server to be returned
        if (!err)
          return xeus::create_successful_reply();
        else
          return xeus::create_error_reply();
    }
    void interpreter::configure_impl()
    {
        pari_init(8000000,1000000);
        cb_pari_err_recover = gp_err_recover;
        disable_color = 0;
        Cthis = (void*)this;
        pariOut->putch = xeus_out_putch;
        pariOut->puts  = xeus_out_puts;
        pariOut->flush = xeus_out_flush;
        pariErr->putch = xeus_err_putch;
        pariErr->puts  = xeus_err_puts;
        pariErr->flush = xeus_err_flush;
        pari_xeus_plot_init(640,400);
        sd_help("gphelp -detex -utf8 -ch 4 -cb 0 -cu 2",0);
        pari_init_rl();
    }

    nl::json interpreter::is_complete_request_impl(const std::string& code)
    {
        // Insert code here to validate the ``code``
        // and use `create_is_complete_reply` with the corresponding status
        // "unknown", "incomplete", "invalid", "complete"
        (void) code;
        return xeus::create_is_complete_reply("complete"/*status*/, "   "/*indent*/);
    }

    nl::json interpreter::complete_request_impl(const std::string& code,
                                                     int cursor_pos)
    {
        nl::json nj;
        long pos;
        char ** c = pari_completion_matches(&pari_rl, code.c_str(), cursor_pos,&pos);
        while (*c) nj.push_back(*c++);
        return xeus::create_complete_reply(nj, pos, cursor_pos);
    }

    nl::json interpreter::inspect_request_impl(const std::string& /*code*/,
                                                      int /*cursor_pos*/,
                                                      int /*detail_level*/)
    {
        
        return xeus::create_inspect_reply(true/*found*/, 
            {{std::string("text/plain"), std::string("hello!")}}, /*data*/
            {{std::string("text/plain"), std::string("hello!")}}  /*meta-data*/
        );
         
    }

    void interpreter::shutdown_request_impl() {
        pari_close();
    }

    nl::json interpreter::kernel_info_request_impl()
    {

        const std::string  protocol_version = "5.3";
        const std::string  implementation = "xgp";
        const std::string  implementation_version = XEUS_GP_VERSION;
        const std::string  language_name = "gp";
        const std::string  language_version = PARIVERSION;
        const std::string  language_mimetype = "text/x-gp";;
        const std::string  language_file_extension = "gp";;
        const std::string  language_pygments_lexer = "gp";
        const std::string  language_codemirror_mode = "";
        const std::string  language_nbconvert_exporter = "";
        const std::string  banner = "PARI/GP";
        const bool         debugger = false;
        const nl::json     help_links = nl::json::array();

        return xeus::create_info_reply(
            protocol_version,
            implementation,
            implementation_version,
            language_name,
            language_version,
            language_mimetype,
            language_file_extension,
            language_pygments_lexer,
            language_codemirror_mode,
            language_nbconvert_exporter,
            banner,
            debugger,
            help_links
        );
    }

}
