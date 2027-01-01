const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { join } = require('node:path');
const { test } = require('node:test');
const vm = require('node:vm');

const source = readFileSync(join(__dirname,'app.js'),'utf8');
function extract(name,next) {
  const start = source.indexOf('  function '+name+'(');
  const end = source.indexOf('  function '+next+'(',start);
  assert.ok(start>=0 && end>start);
  return source.slice(start,end);
}

test('link activation and history each leave exactly one current item and panel',()=>{
  const names=['dashboard','diagnostics','training','measurements'];
  const aria=new Map();
  const classes=()=>{const on=new Set();return {
    toggle(key,yes){if(yes)on.add(key);else on.delete(key);},
    contains:key=>on.has(key),
  };};
  const navItems=names.map(name=>({
    dataset:{page:name},classList:classes(),
    setAttribute(key,value){assert.equal(key,'aria-current');aria.set(name,value);},
    removeAttribute(key){assert.equal(key,'aria-current');aria.delete(name);},
  }));
  const pages=names.map(name=>({id:'page-'+name,classList:classes(),contains:()=>false}));
  const location={hash:'#dashboard'};
  const state=vm.runInNewContext(
    extract('openPage','shouldHandleRouteClick')+
    extract('requestedPageName','restorePage')+
    extract('restorePage','reconcileHistoryPage')+
    '({openPage,restorePage})',{
      pages,navItems,window:{location},document:{activeElement:null},
      isKnownPage:name=>names.includes(name),
      finishPatientEditor(){},updatePageLabel(){},setMobileMenuOpen(){},
      breadcrumb:{focus(){}},sidebar:{classList:classes()},compactLayout:{matches:false},mobileMenu:{},
    });
  const verify=name=>{
    assert.deepEqual([...aria],[[name,'page']]);
    assert.deepEqual(navItems.filter(x=>x.classList.contains('active')).map(x=>x.dataset.page),[name]);
    assert.deepEqual(pages.filter(x=>x.classList.contains('active')).map(x=>x.id),['page-'+name]);
  };
  state.restorePage();verify('dashboard');
  state.openPage('diagnostics');verify('diagnostics');
  state.openPage('measurements');verify('measurements');
  location.hash='#training';state.restorePage(true);verify('training');
  location.hash='#dashboard';state.restorePage(true);verify('dashboard');
});
