'use strict';

// Trace octagons in local CSS pixels. A percentage cut would give a tall
// tablet and a wide caption different corner angles. All facets share vertices.
window.createStoneRelief = svg => {
  let index=0, lastTitle;
  const shapes=new WeakMap();
  function draw(node,w,h) {
    const {drawing,kind,id}=shapes.get(node);
    if(w<2||h<2) return;
    const dim=Math.min(w,h);
    const outer=kind==='frame', tall=kind==='vital', title=kind==='title';
    const bevel=dim*(tall ? .068:title ? .105:outer ? .021:.065);
    const cut=dim*(tall ? .125:outer ? .035:.18);
    const polygon=(inset)=>{
      const d=Math.max(0,cut-(2-Math.SQRT2)*inset);
      const a=inset,b=w-a,c=h-a;
      return [[a+d,a],[b-d,a],[b,a+d],[b,c-d],[b-d,c],[a+d,c],[a,c-d],[a,a+d]];
    };
    const pieces=[];
    const shape=(points,fill,stroke='none',width=0)=>{
      pieces.push(svg('polygon',{points:points.map(p=>p.join(',')).join(' '),
        fill,stroke,'stroke-width':width,'stroke-linejoin':'round'}));
    };
    const border=Math.max(.85,Math.min(2,dim*(tall ? .01:.018)));
    const rim=polygon(border),well=polygon(border+bevel);
    if(outer) {
      shape(rim,'none','var(--edge)',1.5);
      shape(well,'none','#3d5067',1.2);
    } else {
      const shades=['#506680','#3d516b','#26374b','#1c2a3c','#152030','#223044','#405570','#637991'];
      shape(rim,'var(--stone)');
      for(let edge=0;edge<8;edge++){
        const next=(edge+1)%8;
        shape([rim[edge],rim[next],well[next],well[edge]],shades[edge]);
      }
      shape(rim,'none','url(#'+id+'-edge)',border);
      shape(well,'url(#'+id+'-face)','#7287a1',Math.max(.7,border*.65));
      if(tall||title) {
        const inset=bevel+border+dim*.045;
        for(const y of [inset,h-inset]) {
          pieces.push(svg('line',{x1:cut+bevel,y1:y,x2:w-cut-bevel,y2:y,
            stroke:'#9fb2ca','stroke-opacity':.26,'stroke-width':1.2}));
        }
      }
    }
    drawing.replaceChildren(...pieces);
  }
  const observer=new ResizeObserver(entries=>{
    for(const entry of entries){
      const size=entry.borderBoxSize?.[0];
      draw(entry.target,size?.inlineSize||entry.target.offsetWidth,size?.blockSize||entry.target.offsetHeight);
    }
  });
  return (node,kind)=>{
    if(!node||shapes.has(node))return;
    if(kind==='title') {
      if(lastTitle) observer.unobserve(lastTitle);
      lastTitle=node;
    }
    const id='slab'+(++index);
    const relief=svg('svg',{'aria-hidden':'true',width:'100%',height:'100%'});
    relief.classList.add('stone-relief');
    const defs=svg('defs',{});
    const gradient=(name,colors,x2)=>{
      const g=svg('linearGradient',{id:id+'-'+name,x1:'0%',y1:'0%',x2,y2:'100%'});
      colors.forEach((color,i)=>g.append(svg('stop',{offset:i/(colors.length-1),'stop-color':color})));
      defs.append(g);
    };
    gradient('edge',['#c2d7ee','#7f98b7','#445b76'],'65%');
    gradient('face',kind==='vital'?['#1f2837','#29384b']:['#334256','#202938'],'20%');
    const drawing=svg('g',{});
    relief.append(defs,drawing);
    shapes.set(node,{drawing,kind,id});
    node.classList.add('carved');
    node.append(relief);
    observer.observe(node,{box:'border-box'});
  };
};
