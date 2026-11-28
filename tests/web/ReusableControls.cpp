/** Regression tests for reusable controls and browser infrastructure. */
#include "emp/prefab/FormField.hpp"
#include "emp/prefab/IconButton.hpp"
#include "emp/prefab/ValueBox.hpp"
#include "emp/web/Canvas.hpp"
#include "emp/web/DeferredUpdate.hpp"
#include "emp/web/Details.hpp"
#include "emp/web/DOMState.hpp"
#include "emp/web/EditableText.hpp"
#include "emp/web/FileInput.hpp"
#include "emp/web/LocalStorage.hpp"
#include "emp/web/Selector.hpp"
#include "emp/web/SplitPane.hpp"
#include "emp/web/Table.hpp"
#include "emp/web/_MochaTestRunner.hpp"

struct ReusableControls : emp::web::BaseTest {
  int changes = 0, linked_changes = 0, edits = 0, frames = 0, files = 0, errors = 0, tasks = 0, attempts = 0, controlled_changes = 0;
  emp::web::Table table{2, 2, "class_table"};
  emp::web::Div classes{"classes", "first\tsecond first"};
  emp::web::Input input{[this](std::string) { ++changes; }, "text", "", "silent"};
  emp::prefab::NumericValueControl numeric{
    "Rate", "A transformed value", "2", "double",
    [this](const std::string &) { ++linked_changes; }, "numeric",
    {.to_slider = [](const std::string & s) { return emp::to_string(emp::from_string<double>(s) * 10); },
     .from_slider = [](const std::string & s) { return emp::to_string(emp::from_string<double>(s) / 10); }}};
  emp::web::Input rejected{[this](std::string) {
    ++attempts; rejected.RejectValue("ok", "Rejected by caller");
  }, "text", "", "rejected"};
  emp::prefab::NumericValueControl controlled{"Controlled", "", "0.5", "double",
    [this](const std::string &) { ++controlled_changes; }, "controlled", {.link_updates = false}};
  emp::prefab::FormField field{
    emp::web::Input([](std::string) {}, "number", "", "field_input"),
    "Speed", "Choose a speed", "m/s", "field"};
  emp::web::Selector selector{"selector", "select-control"};
  emp::web::EditableText editor{"original", [this](const std::string &) { ++edits; }, "Edit name", "editor"};
  emp::web::Details details{"Disclosure", "details"};
  emp::web::Canvas canvas{4, 4, "pixels"};
  emp::web::SplitPane split;
  emp::web::DOMState saved;
  emp::web::DeferredUpdate deferred{[this] { ++frames; }};
  emp::web::DeferredUpdate task{[this] { if (++tasks == 1) task.Request(); },
                                 emp::web::DeferredUpdate::Schedule::Task};
  emp::web::EditableText cancel_editor{"keep", [this](const std::string &) { ++edits; },
    "Edit with cancel", "cancel_editor", "", emp::web::EditableText::Blur::Cancel};
  emp::web::FileInput file{std::function<void(const emp::web::FileData &)>{[this](const auto & data) {
    Require(data.name == "résumé.bin");
    Require(data.mime_type == "application/octet-stream");
    Require(data.contents == std::string("A\0\xff\xc3\xa9", 5));
    ++files;
  }}, "file"};
  emp::JSCallback action{[this](int code) { Act(code); }};
  emp::JSCallback counters{[this](int code) -> int {
    switch (code) {
      case 0: return changes;
      case 1: return linked_changes;
      case 2: return edits;
      case 3: return frames;
      case 4: return files;
      case 5: return errors;
      case 6: return tasks;
      case 7: return attempts;
      default: return controlled_changes;
    }
  }};

  ReusableControls() : BaseTest({"emp_test_container"}) {
    classes.AddAttr("class", "third second");
    emp::web::Style style;
    style.AddClass("fourth fifth");
    Require(style.GetNClasses() == 2);
    classes.SetCSS(style).RemoveClass("third").ToggleClass("sixth", true);
    Require(classes.GetAttr("class") == "first second fifth fourth sixth");
    input.SetValueSilently("initial");
    input.Validator([](const std::string & value) { return value == "bad" ? "Try again" : ""; });
    selector.AddOption("a&b", "A < B").AddOption("other", "Other");
    selector.SelectValue("a&b");
    selector.Callback([this](const std::string & value) { Require(value == "other"); ++changes; });
    file.OnError([this](const std::string &) { ++errors; });
    auto & doc = Doc("emp_test_container");
    table.GetCell(0, 0).AddClass("cell original");
    table.GetRow(1).SetClasses("row original");
    doc << table;
    doc << classes;
    doc << input;
    doc << numeric;
    doc << controlled;
    rejected.SetValueSilently("ok");
    doc << rejected;
    doc << selector;
    doc << editor;
    doc << cancel_editor;
    doc << details;
    doc << emp::prefab::IconButton([] {}, "◀", "Back", "", "icon", "custom button");
    doc << emp::prefab::IconButton([] {}, "data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg'/%3E", "Save", "Save", "image", "", true);
    doc << file;
    doc << field;
    doc << "<div id='patch'></div><div id='split'><div id='pane'></div><div id='divider'></div></div>";
    doc << canvas;
    numeric.GetSlider().Min(0).Max(100).Step("any");
    numeric.GetNumberInput().Min(0).Max(10).Step("any");
    numeric.SetValueSilently("2");
    Require(changes == 0 && linked_changes == 0);
  }

  void Act(int code) {
    switch (code) {
      case 0:
        classes.AddAttr("class", "active first").RemoveClass("fourth fifth")
               .ToggleClass("second", false);
        Require(classes.GetAttr("class") == "first sixth active");
        break;
      case 1: input.SetValueSilently("updated"); break;
      case 2:
        Require(input.GetCurrValue() == "updated");
        Require(input.GetValidationError() == "Try again");
        break;
      case 3:
        input.Value("legacy");
        Require(input.GetCurrValue() == "legacy");
        break;
      case 4:
        Require(numeric.GetNumberInput().GetCurrValue() == "3");
        numeric.SetValueSilently("4");
        break;
      case 5:
        classes.SetClasses("replacement\nlast");
        classes.Redraw();
        break;
      case 6: deferred.Request(); deferred.Request(); deferred.Request(); break;
      case 7: {
        emp::web::DeferredUpdate cancelled([this] { frames += 100; });
        cancelled.Request();
        break;
      }
      case 8: {
        emp::JSCallback handle([] {});
        const auto id = handle.GetID();
        emp::JSCallback moved(std::move(handle));
        Require(!handle && moved);
        moved.Reset();
        Require(!emp::IsJSCallbackActive(id));
        EM_ASM({ emp.Callback($0); }, id); // Stale queued invocation is harmless.
        emp::JSCallback self;
        self = emp::JSCallback([&self] { self.Reset(); });
        EM_ASM({ emp.Callback($0); }, self.GetID());
        Require(!self);
        break;
      }
      case 9: {
        const auto set = emp::web::LocalStorage::Set("emp-test", "Unicode: é Ω");
        Require(bool(set));
        const auto value = emp::web::LocalStorage::Get("emp-test");
        Require(value && value->has_value() && **value == "Unicode: é Ω");
        Require(bool(emp::web::LocalStorage::Remove("emp-test")));
        const auto missing = emp::web::LocalStorage::Get("emp-test");
        Require(missing && !missing->has_value());
        break;
      }
      case 10: {
        Require(saved.Capture("patch"));
        break;
      }
      case 11: saved.Restore("patch"); break;
      case 12:
        Require(emp::web::PatchHTML("patch",
          "<div id='row2'>two changed</div><div id='row1'>one</div>"
          "<details id='disclosure'><summary>New summary</summary>content</details>"
          "<input id='focus' value='new value'>"
          "<div id='resize' data-emp-preserve-size style='overflow:auto;width:50px;height:20px'>"
          "<div style='height:500px'>scroll</div></div>"));
        break;
      case 13: {
        const std::array<uint32_t, 4> pixels{0xff0000ff, 0xff00ff00, 0xffff0000, 0xffffffff};
        canvas.UploadPixels(pixels, 2, 2, 5, 5);
        break;
      }
      case 14: {
        emp::web::Canvas deferred_canvas(3, 3, "later_pixels");
        const std::array<uint32_t, 1> pixels{0xff123456};
        deferred_canvas.UploadPixels(pixels, 1, 1);
        Doc("emp_test_container") << deferred_canvas;
        break;
      }
      case 15: {
        const auto result = emp::TryDownloadFile("résumé.bin", std::string("A\0\xff\xc3\xa9", 5),
                                                 "application/octet-stream");
        Require(bool(result));
        break;
      }
      case 16: split.Reset(); break;
      case 17: {
        emp::web::Div parent("siblings");
        emp::web::Div child("child");
        parent << child;
        child.AppendSibling(emp::web::Element("aside", "sibling", "a b"));
        Doc("emp_test_container") << parent;
        break;
      }
      case 19: Require(split.Bind("split", "pane", "divider")); break;
      case 20: task.Request(); task.Request(); break;
      case 21:
        table.GetCell(0, 0).AddAttr("class", "active cell").RemoveClass("original");
        table.GetRow(1).ToggleClass("original", false).AddClass("active");
        Require(table.GetAttr("class").empty());
        Require(table.GetCell(0, 0).HasClass("active"));
        break;
      case 22: controlled.SetValueSilently("0.75"); break;
      case 23: field.SetValidationError("Choose another speed"); break;
      case 24: field.ClearValidationError(); break;
      case 18:
        Require(!emp::web::LocalStorage::Set("emp-test", "blocked"));
        Require(!emp::web::LocalStorage::Get("emp-test"));
        break;
    }
  }

  void Describe() override {
    EM_ASM({
      const act = code => emp.Callback($0, code);
      const count = code => emp.Callback($1, code);
      const get = id => document.getElementById(id);
      describe('Reusable controls and infrastructure', function() {
        it('unifies constructor, Style, and attribute classes before and after activation', function() {
          chai.assert.sameMembers([...get('classes').classList], ['first','second','fourth','fifth','sixth']);
          act(0); chai.assert.equal(get('classes').className, 'first sixth active');
          act(5); chai.assert.equal(get('classes').className, 'replacement last');
        });
        it('routes class mutations to table cells and rows', function() {
          const table = get('class_table');
          chai.assert.equal(table.rows[0].cells[0].className, 'cell original');
          act(21);
          chai.assert.equal(get('class_table').rows[0].cells[0].className, 'cell active');
          chai.assert.equal(get('class_table').rows[1].className, 'row active');
          chai.assert.equal(get('class_table').className, "");
        });
        it('silently initializes and updates the existing focused input', function() {
          const node = get('silent'); node.focus(); node.setSelectionRange(1, 3);
          chai.assert.equal(count(0), 0); act(1);
          chai.assert.strictEqual(get('silent'), node);
          chai.assert.strictEqual(document.activeElement, node);
          chai.assert.equal(node.value, 'updated'); chai.assert.equal(count(0), 0);
        });
        it('rejects and retries without synthetic events; clears validation on input', function() {
          const node = get('silent');
          for (let i = 0; i < 2; ++i) {
            node.value = 'bad'; node.dispatchEvent(new Event('change')); act(2);
            chai.assert.equal(node.value, 'updated'); chai.assert.equal(count(0), 0);
            chai.assert.equal(node.validationMessage, 'Try again');
            node.dispatchEvent(new Event('input')); chai.assert.equal(node.validationMessage, "");
          }
          node.value = 'accepted'; node.dispatchEvent(new Event('change'));
          chai.assert.equal(count(0), 1); act(3); chai.assert.equal(count(0), 2);
          chai.assert.equal(get('silent').value, 'legacy');
        });
        it('restores caller-rejected values and allows an identical retry', function() {
          const node = get('rejected'); node.focus();
          for (let i = 0; i < 2; ++i) {
            node.value = 'retry'; node.dispatchEvent(new Event('change'));
            chai.assert.equal(node.value, 'ok'); chai.assert.strictEqual(document.activeElement, node);
          }
          chai.assert.equal(count(7), 2);
        });
        it('leaves linked updates under caller control when requested', function() {
          const slider = get('controlled').querySelector('input[type=range]');
          const number = get('controlled').querySelector('input[type=number]');
          slider.value = '0.75'; slider.dispatchEvent(new Event('change'));
          chai.assert.equal(number.value, '0.5'); chai.assert.equal(count(8), 1);
          act(22); chai.assert.equal(number.value, '0.75'); chai.assert.equal(count(8), 1);
        });
        it('links transformed controls once per edit without callbacks on synchronization', function() {
          const slider = get('numeric').querySelector('input[type=range]');
          const number = get('numeric').querySelector('input[type=number]');
          slider.value = '30'; slider.dispatchEvent(new Event('change'));
          chai.assert.equal(number.value, '3');
          chai.assert.equal(slider.getAttribute('aria-valuetext'), '3');
          chai.assert.equal(count(1), 1); act(4);
          chai.assert.equal(slider.value, '40'); chai.assert.equal(number.value, '4');
          chai.assert.equal(count(1), 1);
          number.value = '5'; number.dispatchEvent(new Event('change'));
          chai.assert.equal(slider.value, '50'); chai.assert.equal(count(1), 2);
        });
        it('separates selector values from escaped display labels', function() {
          const select = get('selector'); chai.assert.equal(select.value, 'a&b');
          chai.assert.equal(select.options[0].textContent, 'A < B');
          select.value = 'other'; select.dispatchEvent(new Event('change'));
          chai.assert.equal(count(0), 3);
        });
        it('provides accessible buttons, labels, help, units, and native disclosures', function() {
          chai.assert.equal(get('icon').getAttribute('aria-label'), 'Back');
          chai.assert.equal(get('icon').querySelector('span').getAttribute('aria-hidden'), 'true');
          chai.assert.equal(get('image').querySelector('img').alt, "");
          chai.assert.equal(get('field').querySelector('label').htmlFor, 'field_input');
          const ids = get('field_input').getAttribute('aria-describedby').split(' ');
          chai.assert.equal(ids.length, 3); ids.forEach(id => chai.assert.isNotNull(get(id)));
          get('details').querySelector('summary').click(); chai.assert.isTrue(get('details').open);
          const input = get('field_input'); input.focus(); act(23);
          chai.assert.equal(get('field_feedback').textContent, 'Choose another speed');
          chai.assert.equal(input.validationMessage, 'Choose another speed');
          chai.assert.strictEqual(document.activeElement, input); act(24);
          chai.assert.equal(get('field_feedback').textContent, "");
          chai.assert.equal(input.validationMessage, "");
        });
        it('edits text by mouse/keyboard with commit, cancel, and blur', function() {
          const node = get('editor');
          node.dispatchEvent(new MouseEvent('dblclick')); node.textContent = 'cancelled';
          node.dispatchEvent(new KeyboardEvent('keydown', {key:'Escape'}));
          chai.assert.equal(node.textContent, 'original'); chai.assert.equal(count(2), 0);
          node.dispatchEvent(new KeyboardEvent('keydown', {key:'Enter'})); node.textContent = 'committed';
          node.dispatchEvent(new KeyboardEvent('keydown', {key:'Enter'}));
          chai.assert.equal(count(2), 1);
          node.dispatchEvent(new KeyboardEvent('keydown', {key:'F2'})); node.textContent = 'blurred';
          node.blur(); chai.assert.equal(count(2), 2);
          const cancelled = get('cancel_editor');
          cancelled.dispatchEvent(new MouseEvent('dblclick')); cancelled.textContent = 'discard';
          cancelled.blur(); chai.assert.equal(cancelled.textContent, 'keep');
          chai.assert.equal(count(2), 2);
        });
        it('disposes callbacks safely, including self-disposal', function() { act(8); });
        it('coalesces updates and cancels destroyed owners', function(done) {
          act(6); act(7);
          requestAnimationFrame(() => { chai.assert.equal(count(3), 1); done(); });
        });
        it('schedules a subsequent task when requested during an update', function(done) {
          act(20);
          let polls = 0;
          const timer = setInterval(() => {
            if (count(6) === 2) { clearInterval(timer); done(); }
            else if (++polls > 100) { clearInterval(timer); done(new Error('task was not rescheduled')); }
          }, 10);
        });
        it('round-trips Unicode storage and reports unavailable storage', function() {
          act(9);
          const descriptor = Object.getOwnPropertyDescriptor(window, 'localStorage');
          Object.defineProperty(window, 'localStorage', {configurable:true, get() { throw new Error('blocked'); }});
          try { act(18); } finally { Object.defineProperty(window, 'localStorage', descriptor); }
        });
        it('patches keyed nodes while preserving focus, selection, scroll, disclosure and resized dimensions', function() {
          get('patch').innerHTML = "<div id='row1'>one</div><div id='row2'>two</div>"
            + "<details id='disclosure' open><summary>Summary</summary>content</details>"
            + "<input id='focus' value='old value'>"
            + "<div id='resize' data-emp-preserve-size style='overflow:auto;width:70px;height:40px'>"
            + "<div style='height:500px'>scroll</div></div>";
          const first = get('row1'); const second = get('row2'); const focus = get('focus');
          focus.focus(); focus.setSelectionRange(1, 4); get('resize').scrollTop = 37;
          // At fractional DPR, browsers quantize scroll positions to device pixels.
          const originalScroll = get('resize').scrollTop;
          act(12);
          chai.assert.strictEqual(get('patch').firstChild, second); chai.assert.strictEqual(get('row1'), first);
          chai.assert.strictEqual(document.activeElement, focus); chai.assert.equal(focus.selectionStart, 1);
          chai.assert.isTrue(get('disclosure').open); chai.assert.equal(get('resize').style.height, '40px');
          chai.assert.equal(get('resize').scrollTop, originalScroll);
          act(10); get('disclosure').open = false; get('resize').style.height = '60px'; act(11);
          chai.assert.isTrue(get('disclosure').open); chai.assert.equal(get('resize').style.height, '40px');
        });
        it('supports keyboard split panes and removes listeners on disposal', function() {
          act(19); const divider = get('divider'); divider.dispatchEvent(new KeyboardEvent('keydown', {key:'End'}));
          chai.assert.equal(divider.getAttribute('aria-valuenow'), '90');
          act(16); divider.dispatchEvent(new KeyboardEvent('keydown', {key:'Home'}));
          chai.assert.equal(divider.getAttribute('aria-valuenow'), '90');
        });
        it('uploads RGBA pixels with DPR sizing, reused buffers and safe deferred ownership', function(done) {
          act(13); const canvas = get('pixels'); const image = emp_i.pixelUploads.get('pixels').image;
          act(13); chai.assert.strictEqual(emp_i.pixelUploads.get('pixels').image, image);
          chai.assert.equal(canvas.width, Math.max(2, Math.round(5 * devicePixelRatio)));
          chai.assert.deepEqual([...canvas.getContext('2d').getImageData(0,0,1,1).data], [255,0,0,255]);
          act(14); requestAnimationFrame(() => {
            chai.assert.deepEqual([...get('later_pixels').getContext('2d').getImageData(0,0,1,1).data], [86,52,18,255]);
            done();
          });
        });
        it('appends siblings explicitly even from a container widget', function() {
          act(17); chai.assert.equal(get('sibling').parentElement.id, 'siblings');
          chai.assert.equal(get('sibling').className, 'a b');
        });
        it('reads exact binary/Unicode data and permits the same file twice', function(done) {
          const input = get('file');
          const file = new File([new Uint8Array([65,0,255,195,169])], 'résumé.bin', {type:'application/octet-stream'});
          const read = () => {
            const transfer = new DataTransfer(); transfer.items.add(file);
            input.files = transfer.files; input.dispatchEvent(new Event('change'));
          };
          read(); chai.assert.equal(input.value, "");
          let iterations = 0;
          const timer = setInterval(() => {
            if (count(4) === 1) read();
            if (count(4) >= 2) { clearInterval(timer); done(); }
            else if (++iterations > 100) {
              clearInterval(timer); done(new Error('File reads=' + count(4) + ', errors=' + count(5)
                + ', handler=' + input.getAttribute('onchange')));
            }
          }, 10);
        });
        it('reports file-read errors without invoking the content callback', function() {
          const NativeReader = window.FileReader;
          const before = count(4);
          window.FileReader = class {
            readAsArrayBuffer() { this.error = new Error('read failed'); this.onerror(); }
          };
          const transfer = new DataTransfer(); transfer.items.add(new File(['x'], 'error.bin'));
          const input = get('file'); input.files = transfer.files;
          try { input.dispatchEvent(new Event('change')); } finally { window.FileReader = NativeReader; }
          chai.assert.equal(count(5), 1); chai.assert.equal(count(4), before);
          chai.assert.equal(input.value, "");
        });
        it('creates a binary download blob and preserves Unicode filename', async function() {
          const oldCreate = URL.createObjectURL; const oldClick = HTMLAnchorElement.prototype.click;
          let blob; let filename;
          URL.createObjectURL = value => { blob = value; return 'blob:test'; };
          HTMLAnchorElement.prototype.click = function() { filename = this.download; };
          try { act(15); } finally {
            URL.createObjectURL = oldCreate; HTMLAnchorElement.prototype.click = oldClick;
          }
          chai.assert.equal(filename, 'résumé.bin'); chai.assert.equal(blob.type, 'application/octet-stream');
          chai.assert.deepEqual([...new Uint8Array(await blob.arrayBuffer())], [65,0,255,195,169]);
        });
      });
    }, action.GetID(), counters.GetID());
  }
};

emp::web::MochaTestRunner runner;
int main() {
  runner.Initialize({"emp_test_container"});
  runner.AddTest<ReusableControls>("Reusable controls");
  runner.Run();
}
