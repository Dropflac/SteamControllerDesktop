'use strict';
const all = selector => [...document.querySelectorAll(selector)];
const get = selector => document.querySelector(selector);
for(const link of all('.langs a')){
  link.addEventListener('click',()=>{
    try{localStorage.setItem('scd-lang',link.lang)}catch{}
    link.hash=location.hash;
  });
}
const buttons=all('.hot');
const hint=get('#hint');
const hintDefault=hint.textContent;
for(const button of buttons){
  button.addEventListener('click',()=>{
    const active=button.getAttribute('aria-pressed')==='true';
    for(const key of buttons)key.setAttribute('aria-pressed',String(key===button&&!active));
    hint.textContent=active?hintDefault:button.dataset.tip;
  });
}
const features=all('.item');
const shots=all('.shot');
function show(index){
  features.forEach((item,i)=>{
    const selected=i===index;
    item.classList.toggle('selected',selected);
    item.querySelector('button').setAttribute('aria-expanded',String(selected));
    item.querySelector('p').hidden=!selected;
    shots[i].hidden=!selected;
  });
}
features.forEach((item,index)=>{
  item.querySelector('button').addEventListener('click',()=>show(index));
});
show(0);
const viewer=get('dialog:not(#film)');
if(viewer.showModal){
  shots.forEach(shot=>shot.addEventListener('click',event=>{
    if(event.ctrlKey||event.metaKey||event.shiftKey)return;
    event.preventDefault();
    viewer.querySelector('img').src=shot.href;
    viewer.querySelector('img').alt=shot.querySelector('img').alt;
    viewer.showModal();
  }));
  viewer.querySelector('button').addEventListener('click',()=>viewer.close());
  viewer.addEventListener('click',event=>{if(event.target===viewer)viewer.close()});
}
const film=get('#film');
const video=film.querySelector('video');
const watch=get('.watch');
if(film.showModal){
  watch.addEventListener('click',event=>{
    if(event.ctrlKey||event.metaKey||event.shiftKey||event.altKey)return;
    event.preventDefault();
    film.showModal();
    video.src=watch.href;
    video.play().catch(()=>{ /* Native controls and the MP4 link remain available. */ });
  });
  film.querySelector('button').addEventListener('click',()=>film.close());
  film.addEventListener('click',event=>{if(event.target===film)film.close()});
  film.addEventListener('close',()=>{
    video.pause();
    video.removeAttribute('src');
    video.load();
  });
}
function verify(){if(location.hash==='#verify')get('#verify').open=true}
get('a[href="#verify"]').addEventListener('click',()=>{get('#verify').open=true});
window.addEventListener('hashchange',verify);
verify();
