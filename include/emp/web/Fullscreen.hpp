/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2026 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 * @file include/emp/web/Fullscreen.hpp
 */
/** Owned fullscreen panel control with viewport fallback and aspect fitting. */
#pragma once
#ifndef INCLUDE_EMP_WEB_FULLSCREEN_HPP_GUARD
#define INCLUDE_EMP_WEB_FULLSCREEN_HPP_GUARD
#include <cmath>

#include "DeferredUpdate.hpp"

namespace emp::web {
  struct FullscreenOptions {
    bool native_fullscreen = true;
    bool escape_exits      = true;
    std::string content_id;
    double aspect_ratio = 0;  ///< Zero leaves content sizing to the caller.
  };

  class Fullscreen {
    JSCallback changed, fitted;
    DeferredUpdate deferred;
    JSCallback resized;
  public:
    explicit Fullscreen(const std::string & panel_id,
                        const FullscreenOptions & options          = {},
                        std::function<void(bool)> on_change        = {},
                        std::function<void(double, double)> on_fit = {})
      : changed([on_change](int active) {
        if (on_change) { on_change(active != 0); }
      })
      , fitted([on_fit](double w, double h) {
        if (on_fit) { on_fit(w, h); }
      })
      , deferred([this] { Fit(); })
      , resized([this] { deferred.Request(); }) {
      emp_assert(std::isfinite(options.aspect_ratio) && options.aspect_ratio >= 0);
      MAIN_THREAD_EM_ASM({ (function() {
        const states=emp_i.fullscreenControllers||(emp_i.fullscreenControllers=new Map());
        const token=$0,changed=$1,fitted=$2,id=UTF8ToString($3),contentId=UTF8ToString($4);
        const state={active:false,disposed:false,native:false,generation:0,ratio:$5,panel:null,content:null};
        const save=(node,keys)=>keys.map(key=>[key,node.style.getPropertyValue(key),node.style.getPropertyPriority(key)]);
        const restore=(node,saved)=>{if(node&&saved){for(const [key,value,priority] of saved){node.style.setProperty(key,value,priority);
}}};
        const notify=()=>{if(!state.disposed){emp.Callback(changed,state.active?1:0);
}};
        const schedule=()=>{if(!state.disposed){emp.Callback(token);
}};
        const observer=new ResizeObserver(schedule);
        state.fit=()=>{
          if(!state.active||state.disposed){return;
}
          const content=document.getElementById(contentId);
          if(content!==state.content){restore(state.content,state.contentStyle);state.content=content;state.contentStyle=content?save(content,['width','height','max-width','max-height']):null;}
          const bounds=(content?.parentElement||state.panel).getBoundingClientRect();
          let w=bounds.width,h=bounds.height;
          if(state.ratio>0){w=Math.min(w,h*state.ratio);h=w/state.ratio;}
          if(content&&state.ratio>0){content.style.width=w+'px';content.style.height=h+'px';content.style.maxWidth='100%';content.style.maxHeight='100%';}
          if(!state.disposed){emp.Callback(fitted,w,h);
}
        };
        const apply=()=>{
          state.panelStyle=save(state.panel,['position','inset','z-index','width','height','max-width','max-height','margin']);
          Object.assign(state.panel.style,{position:'fixed',inset:'0px',zIndex:'2147483646',width:'100%',height:'100dvh',maxWidth:'none',maxHeight:'none',margin:'0px'});
        };
        state.refresh=()=>{
          const panel=document.getElementById(id);
          if(panel!==state.panel){
            ++state.generation;
            const previous=state.panel;
            const exitPrevious=state.native&&document.fullscreenElement===previous;
            state.native=false;
            if(exitPrevious)document.exitFullscreen()?.catch(()=>{});
            restore(state.panel,state.panelStyle);observer.disconnect();state.panel=panel;
            if(panel){observer.observe(panel);if(state.active){apply();
}}
          }
          if(!panel&&state.active){state.exit();
}
          if(state.active){schedule();
}
          return !!panel;
        };
        state.exit=()=>{
          ++state.generation;
          if(!state.active){return;
}
          state.active=false;
          restore(state.panel,state.panelStyle);state.panelStyle=null;
          restore(state.content,state.contentStyle);state.content=null;state.contentStyle=null;
          restore(document.documentElement,state.rootStyle);state.rootStyle=null;
          if(state.native&&document.fullscreenElement===state.panel){document.exitFullscreen()?.catch(()=>{});
}
          state.native=false;notify();
        };
        state.enter=()=>{
          if(state.active||state.disposed||!state.refresh()){return;
}
          state.active=true;const generation=++state.generation;
          state.rootStyle=save(document.documentElement,['overflow']);document.documentElement.style.overflow='hidden';
          apply();notify();schedule();
          const panel=state.panel;
          if($6&&document.fullscreenEnabled&&panel.requestFullscreen){
            try{Promise.resolve(panel.requestFullscreen()).then(()=>{
              if(state.disposed||!state.active||generation!==state.generation){if(document.fullscreenElement===panel){document.exitFullscreen()?.catch(()=>{});
}}
              else{ state.native=document.fullscreenElement===panel;
}
            }).catch(()=>{});}catch(error){/* Viewport fallback is already active. */}
          }
        };
        const fullscreen=()=>{if(state.native&&document.fullscreenElement!==state.panel){state.exit();
}else{ schedule();
}};
        const key=event=>{if($7&&event.key==='Escape'&&state.active){event.preventDefault();state.exit();}};
        document.addEventListener('fullscreenchange',fullscreen);document.addEventListener('keydown',key);
        window.addEventListener('resize',schedule);
        state.dispose=()=>{
          state.disposed=true;state.exit();observer.disconnect();
          document.removeEventListener('fullscreenchange',fullscreen);document.removeEventListener('keydown',key);
          window.removeEventListener('resize',schedule);states.delete(token);
        };
        states.set(token,state);state.refresh();
      })(); },resized.GetID(),changed.GetID(),fitted.GetID(),panel_id.c_str(),options.content_id.c_str(),
        options.aspect_ratio,options.native_fullscreen,options.escape_exits);
    }

    Fullscreen(const Fullscreen &)             = delete;
    Fullscreen & operator=(const Fullscreen &) = delete;

    ~Fullscreen() {
      MAIN_THREAD_EM_ASM({ emp_i.fullscreenControllers ?.get($0) ?.dispose();},resized.GetID());
      deferred.Cancel();
    }

    void Enter() {
      MAIN_THREAD_EM_ASM({ emp_i.fullscreenControllers ?.get($0) ?.enter();},resized.GetID());
    }

    void Exit() {
      MAIN_THREAD_EM_ASM({ emp_i.fullscreenControllers ?.get($0) ?.exit();},resized.GetID());
    }

    void Toggle() {
      if (IsActive()) {
        Exit();
      } else {
        Enter();
      }
    }

    [[nodiscard]] bool IsActive() const {
      return MAIN_THREAD_EM_ASM_INT({ return !!emp_i.fullscreenControllers ?.get($0) ?.active;},resized.GetID());
    }

    bool Refresh() {
      return MAIN_THREAD_EM_ASM_INT({ return !!emp_i.fullscreenControllers ?.get($0) ?.refresh();},resized.GetID());
    }

    void Fit() {
      MAIN_THREAD_EM_ASM({ emp_i.fullscreenControllers ?.get($0) ?.fit();},resized.GetID());
    }

    void SetAspectRatio(double ratio) {
      emp_assert(std::isfinite(ratio) && ratio >= 0);
      MAIN_THREAD_EM_ASM({const s=emp_i.fullscreenControllers?.get($0);if(s){s.ratio=$1;s.fit();}},resized.GetID(),ratio);
    }
  };
}  // namespace emp::web
#endif
