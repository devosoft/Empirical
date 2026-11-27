/** Browser regressions for owned fullscreen and drag/drop controllers. */
#include <memory>

#include "emp/web/_MochaTestRunner.hpp"
#include "emp/web/DragDrop.hpp"
#include "emp/web/Fullscreen.hpp"

struct InteractionControllers : emp::web::BaseTest {
  int changes = 0, fits = 0, drops = 0;
  std::string captured = "original", last_payload;
  std::unique_ptr<emp::web::Fullscreen> fullscreen;
  std::unique_ptr<emp::web::DragDrop> drag;
  emp::JSCallback action{[this](int code) {
    switch (code) {
      case 0:
      case 12:
        fullscreen = std::make_unique<emp::web::Fullscreen>(
          "fullscreen_panel",
          emp::web::FullscreenOptions{.native_fullscreen = code == 12,
                                      .content_id        = "fitted_content",
                                      .aspect_ratio      = 2},
          [this](bool) { ++changes; },
          [this](double, double) { ++fits; });
        break;
      case 1: fullscreen->Enter(); break;
      case 2: fullscreen->Exit(); break;
      case 3: fullscreen->Refresh(); break;
      case 4: fullscreen.reset(); break;
      case 5:
        captured = "original";
        drag     = std::make_unique<emp::web::DragDrop>(
          ".drag-source",
          ".drop-target",
          [this](const auto & event) {
            ++drops;
            last_payload = event.payload;
          },
          [this](const auto &) { return captured; },
          [](const auto &, const auto & target) { return target == "drop_target"; });
        break;
      case 6:  drag->Cancel(); break;
      case 7:  drag.reset(); break;
      case 9:  captured = "replacement"; break;
      case 10: fullscreen->SetAspectRatio(1); break;
    }
  }};
  emp::JSCallback count{[this](int code) -> int {
    return code == 0 ? changes : code == 1 ? fits : drops;
  }};
  emp::JSCallback payload{[this]() -> std::string { return last_payload; }};

  InteractionControllers() : BaseTest({"emp_test_container"}) {
    Doc("emp_test_container") << R"html(
      <div id="fullscreen_panel" style="position:relative;width:400px;height:300px;margin:5px;z-index:3">
        <div style="height:40px">Controls</div><div id="fit_frame" style="width:100%;height:calc(100% - 40px)">
          <div id="fitted_content"></div></div></div>
      <div id="drag_source" class="drag-source" style="position:fixed;left:10px;bottom:10px;width:60px;height:50px;z-index:20">Source</div>
      <div id="drop_target" class="drop-target" style="position:fixed;left:180px;bottom:10px;width:60px;height:50px;z-index:20">Target</div>
      <div id="blocked_target" class="drop-target" style="position:fixed;left:260px;bottom:10px;width:60px;height:50px;z-index:20">Blocked</div>
    )html";
  }

  void Describe() override {
    MAIN_THREAD_EM_ASM({ (function() {
      const act=code=>emp.Callback($0,code),count=code=>emp.Callback($1,code),payload=()=>emp.Callback($2);
      const frames=()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)));
      const point=id=>{const r=document.getElementById(id).getBoundingClientRect();return {x:r.x+r.width/2,y:r.y+r.height/2};};
      const pointer=(type,id,p)=>document.getElementById(id).dispatchEvent(new PointerEvent(type,{bubbles:true,cancelable:true,
        pointerId:3,isPrimary:true,button:0,clientX:p.x,clientY:p.y}));
      describe('Fullscreen controller',function(){
        it('fits content and restores caller styles on Escape',async function(){
          act(0);const panel=document.getElementById('fullscreen_panel');const original=panel.style.position;
          act(1);await frames();chai.assert.equal(panel.style.position,'fixed');chai.assert.equal(count(0),1);
          let r=document.getElementById('fitted_content').getBoundingClientRect();chai.assert.closeTo(r.width/r.height,2,.001);
          act(10);r=document.getElementById('fitted_content').getBoundingClientRect();chai.assert.closeTo(r.width/r.height,1,.001);
          document.dispatchEvent(new KeyboardEvent('keydown',{key:'Escape',bubbles:true,cancelable:true}));
          chai.assert.equal(panel.style.position,original);chai.assert.equal(panel.style.width,'400px');
          chai.assert.equal(document.getElementById('fitted_content').style.width,"");chai.assert.equal(count(0),2);
        });
        it('refreshes after DOM replacement and removes observers on destruction',async function(){
          act(1);const old=document.getElementById('fullscreen_panel');
          const next=document.createElement('div');next.id=old.id;next.style.width='320px';next.style.height='240px';
          next.innerHTML='<div style="width:100%;height:100%"><div id="fitted_content"></div></div>';old.replaceWith(next);
          act(3);await frames();chai.assert.equal(next.style.position,'fixed');
          const before=count(0);act(4);await frames();chai.assert.equal(count(0),before);
          chai.assert.equal(next.style.position,"");chai.assert.equal(next.style.width,'320px');
          chai.assert.equal(emp_i.fullscreenControllers.size,0);
        });
        it('keeps viewport fullscreen when a native-fullscreen panel is replaced',async function(){
          const panel=document.getElementById('fullscreen_panel');let full=null,exits=0;
          const enabled=Object.getOwnPropertyDescriptor(document,'fullscreenEnabled');
          const element=Object.getOwnPropertyDescriptor(document,'fullscreenElement');const exit=document.exitFullscreen;
          Object.defineProperty(document,'fullscreenEnabled',{configurable:true,value:true});
          Object.defineProperty(document,'fullscreenElement',{configurable:true,get:()=>full});
          panel.requestFullscreen=()=>{full=panel;return Promise.resolve();};
          document.exitFullscreen=()=>{++exits;full=null;document.dispatchEvent(new Event('fullscreenchange'));return Promise.resolve();};
          try{
            act(12);act(1);await frames();
            const next=document.createElement('div');next.id=panel.id;next.style.width='320px';next.style.height='240px';
            next.innerHTML='<div style="width:100%;height:100%"><div id="fitted_content"></div></div>';panel.replaceWith(next);
            act(3);await frames();chai.assert.equal(next.style.position,'fixed');chai.assert.equal(exits,1);
            act(4);chai.assert.equal(next.style.position,"");
          }finally{
            document.exitFullscreen=exit;
            if(enabled)Object.defineProperty(document,'fullscreenEnabled',enabled);else delete document.fullscreenEnabled;
            if(element)Object.defineProperty(document,'fullscreenElement',element);else delete document.fullscreenElement;
          }
        });
        it('handles native fullscreen completing after controller destruction',async function(){
          const panel=document.getElementById('fullscreen_panel');let resolve,full=null,exits=0;
          const enabled=Object.getOwnPropertyDescriptor(document,'fullscreenEnabled');
          const element=Object.getOwnPropertyDescriptor(document,'fullscreenElement');
          const exit=document.exitFullscreen;
          Object.defineProperty(document,'fullscreenEnabled',{configurable:true,value:true});
          Object.defineProperty(document,'fullscreenElement',{configurable:true,get:()=>full});
          panel.requestFullscreen=()=>new Promise(done=>{resolve=done;});
          document.exitFullscreen=()=>{++exits;full=null;return Promise.resolve();};
          try{
            act(12);act(1);const before=count(0);act(4);full=panel;resolve();await frames();
            chai.assert.equal(exits,1);chai.assert.equal(count(0),before);chai.assert.equal(emp_i.fullscreenControllers.size,0);
          }finally{
            delete panel.requestFullscreen;document.exitFullscreen=exit;
            if(enabled){Object.defineProperty(document,'fullscreenEnabled',enabled);
}else{ delete document.fullscreenEnabled;
}
            if(element){Object.defineProperty(document,'fullscreenElement',element);
}else{ delete document.fullscreenElement;
}
          }
        });
      });
      describe('Pointer drag/drop controller',function(){
        it('captures payload at pointer-down and only highlights eligible targets',function(){
          act(5);const source=point('drag_source'),target=point('drop_target');
          pointer('pointerdown','drag_source',source);act(9);pointer('pointermove','drop_target',target);
          chai.assert.isTrue(document.getElementById('drop_target').classList.contains('emp-drop-target'));
          chai.assert.isFalse(document.getElementById('blocked_target').classList.contains('emp-drop-target'));
          pointer('pointerup','drop_target',target);chai.assert.equal(count(2),1);chai.assert.equal(payload(),'original');
          const click=new MouseEvent('click',{bubbles:true,cancelable:true});document.getElementById('drop_target').dispatchEvent(click);
          chai.assert.isTrue(click.defaultPrevented);chai.assert.isFalse(document.body.classList.contains('emp-dragging'));
        });
        it('ignores short gestures and rejects blocked drops',function(){
          const source=point('drag_source');pointer('pointerdown','drag_source',source);pointer('pointerup','drag_source',source);
          chai.assert.equal(count(2),1);
          const blocked=point('blocked_target');pointer('pointerdown','drag_source',source);
          pointer('pointermove','blocked_target',blocked);pointer('pointerup','blocked_target',blocked);chai.assert.equal(count(2),1);
        });
        it('cancels gestures and unregisters handlers when destroyed',function(){
          const source=point('drag_source'),target=point('drop_target');
          pointer('pointerdown','drag_source',source);pointer('pointermove','drop_target',target);act(6);
          pointer('pointerup','drop_target',target);chai.assert.equal(count(2),1);
          pointer('pointerdown','drag_source',source);pointer('pointermove','drop_target',target);act(7);
          pointer('pointerup','drop_target',target);chai.assert.equal(count(2),1);
          chai.assert.equal(emp_i.dragDropControllers.size,0);
          chai.assert.equal(document.querySelectorAll('.emp-drop-target').length,0);
          pointer('pointerdown','drag_source',source);pointer('pointermove','drop_target',target);pointer('pointerup','drop_target',target);
          chai.assert.equal(count(2),1);
        });
      });
    })(); },action.GetID(),count.GetID(),payload.GetID());
  }
};

emp::web::MochaTestRunner runner;

int main() {
  runner.Initialize({"emp_test_container"});
  runner.AddTest<InteractionControllers>("Interaction controllers");
  runner.Run();
}
