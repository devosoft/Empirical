/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2026 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 * @file include/emp/web/DragDrop.hpp
 */
/** Owned pointer drag/drop with captured payloads and caller-defined eligibility. */
#pragma once
#ifndef INCLUDE_EMP_WEB_DRAG_DROP_HPP_GUARD
#define INCLUDE_EMP_WEB_DRAG_DROP_HPP_GUARD
#include <cmath>

#include "JSWrap.hpp"

namespace emp::web {
  struct DragDropEvent {
    std::string source_id, target_id, payload;
    double client_x = 0, client_y = 0;
  };

  struct DragDropOptions {
    double threshold           = 5;
    std::string dragging_class = "emp-dragging", target_class = "emp-drop-target";
  };

  class DragDrop {
    JSCallback dropped, payload, eligible;
  public:
    /// Matching sources and targets must have stable element IDs.
    explicit DragDrop(const std::string & sources,
                      const std::string & targets,
                      std::function<void(const DragDropEvent &)> on_drop,
                      std::function<std::string(const std::string &)> capture_payload        = {},
                      std::function<bool(const std::string &, const std::string &)> can_drop = {},
                      const DragDropOptions & options                                        = {})
      : dropped(
          [on_drop](std::string source, std::string target, std::string data, double x, double y) {
            if (on_drop) { on_drop({std::move(source), std::move(target), std::move(data), x, y}); }
          })
      , payload([capture_payload](std::string source) -> std::string {
        return capture_payload ? capture_payload(source) : source;
      })
      , eligible([can_drop](std::string data, std::string target) -> int {
        return !can_drop || can_drop(data, target);
      }) {
      emp_assert(std::isfinite(options.threshold) && options.threshold >= 0);
      MAIN_THREAD_EM_ASM({ (function() {
        const states=emp_i.dragDropControllers||(emp_i.dragDropControllers=new Map());
        const token=$0,payload=$1,eligible=$2,sources=UTF8ToString($3),targets=UTF8ToString($4);
        const activeClass=UTF8ToString($5),targetClass=UTF8ToString($6),threshold=$7;
        let drag=null,disposed=false,suppression=null,timer=null;
        const highlighted=new Set();
        const clear=()=>{
          drag=null;if(activeClass){document.body.classList.remove(activeClass);
}
          if(targetClass){for(const node of highlighted){node.classList.remove(targetClass);
}}
          highlighted.clear();
        };
        const removeSuppression=()=>{
          if(suppression){document.removeEventListener('click',suppression,true);
}
          suppression=null;if(timer!==null){clearTimeout(timer);
}timer=null;
        };
        const down=event=>{
          if(disposed||drag||event.button!==0||event.isPrimary===false){return;
}
          if(event.target.isContentEditable||event.target.closest?.('input,textarea,select')){return;
}
          const source=event.target.closest?.(sources);if(!source?.id){return;
}
          const data=emp.Callback(payload,source.id);if(disposed){return;
}
          drag={source:source.id,payload:data,pointer:event.pointerId,x:event.clientX,y:event.clientY,moved:false};
        };
        const move=event=>{
          if(!drag||event.pointerId!==drag.pointer){return;
}
          if(!drag.moved&&Math.hypot(event.clientX-drag.x,event.clientY-drag.y)<threshold){return;
}
          drag.moved=true;if(activeClass){document.body.classList.add(activeClass);
}
          if(targetClass){for(const node of highlighted){node.classList.remove(targetClass);
}}
          highlighted.clear();
          for(const target of document.querySelectorAll(targets)){
            if(target.id&&emp.Callback(eligible,drag.payload,target.id)){
              if(targetClass){target.classList.add(targetClass);
}highlighted.add(target);
            }
          }
          event.preventDefault();
        };
        const up=event=>{
          if(!drag||event.pointerId!==drag.pointer){return;
}
          const current=drag;clear();if(!current.moved){return;
}
          const target=document.elementFromPoint(event.clientX,event.clientY)?.closest(targets);
          if(!target?.id||!emp.Callback(eligible,current.payload,target.id)){return;
}
          removeSuppression();
          suppression=event=>{event.preventDefault();event.stopImmediatePropagation();removeSuppression();};
          document.addEventListener('click',suppression,true);timer=setTimeout(removeSuppression,0);
          emp.Callback(token,current.source,target.id,current.payload,event.clientX,event.clientY);
        };
        const cancel=event=>{if(!event||event.type==='blur'||event.pointerId===drag?.pointer){clear();
}};
        document.addEventListener('pointerdown',down);document.addEventListener('pointermove',move,{passive:false});
        document.addEventListener('pointerup',up);document.addEventListener('pointercancel',cancel);window.addEventListener('blur',cancel);
        states.set(token,{cancel:clear,dispose:()=>{
          disposed=true;clear();removeSuppression();
          document.removeEventListener('pointerdown',down);document.removeEventListener('pointermove',move);
          document.removeEventListener('pointerup',up);document.removeEventListener('pointercancel',cancel);window.removeEventListener('blur',cancel);
          states.delete(token);
        }});
    })(); },dropped.GetID(),payload.GetID(),eligible.GetID(),sources.c_str(),targets.c_str(),
        options.dragging_class.c_str(),options.target_class.c_str(),options.threshold);
}

DragDrop(const DragDrop &)             = delete;
DragDrop & operator=(const DragDrop &) = delete;

~DragDrop() {
  MAIN_THREAD_EM_ASM({ emp_i.dragDropControllers ?.get($0) ?.dispose();},dropped.GetID());
}

void Cancel() {
  MAIN_THREAD_EM_ASM({ emp_i.dragDropControllers ?.get($0) ?.cancel();},dropped.GetID());
}
}
;
}
#endif
