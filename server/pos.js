"use strict";
const el = id => document.getElementById(id);
let token="", products=[], cart=[], held=[], pending=null, sending=false;
const money = cents => "¥"+(cents/100).toFixed(2);
const info = text => el("msg").textContent=text;
const total = () => cart.reduce((sum,line)=>sum+line.qty*line.cents,0);
async function api(path, data={}) {
    const response=await fetch("/"+path,{method:"POST",headers:{
        "Content-Type":"application/json", Authorization:"Bearer "+token},body:JSON.stringify(data)});
    const result=await response.json();
    if(!response.ok) {
        if(response.status===401) {
            token=""; el("login").hidden=false; el("pos").hidden=el("exit").hidden=true;
        }
        const error=new Error(result.error||"请求失败");
        error.rejected=response.status===409;
        throw error;
    }
    return result;
}
function button(label, action) {
    const b=document.createElement("button");
    b.textContent=label;
    b.onclick=action;
    return b;
}
function adjust(p,delta) {
    if(pending) return info("请先确定上一笔交易的结果");
    const line=cart.find(i=>i.id===p.id);
    const fresh=products.find(i=>i.id===p.id);
    if(delta>0 && (!fresh || (line?.qty||0)>=fresh.stock)) return info("库存不足，请刷新");
    if(line) line.qty+=delta;
    else cart.push({id:p.id,name:p.name,cents:p.cents,qty:1});
    cart=cart.filter(i=>i.qty>0);
    info(""); draw();
}
function draw() {
    el("cart").replaceChildren(...cart.map(line=>{
        const row=document.createElement("div");
        row.className="row";
        const title=document.createElement("span");
        title.textContent=line.name+" × "+line.qty+"　"+money(line.qty*line.cents);
        row.append(title,button("−",()=>adjust(line,-1)),button("+",()=>adjust(line,1)));
        return row;
    }));
    el("total").textContent=money(total());
    el("hold").textContent=held.length?"恢复":"挂单";
    el("paid").disabled=!!pending;
    el("pay").disabled=sending;
    el("pay").textContent=pending?"重试原订单":"确认收款";
}
function catalog() {
    const key=el("filter").value.trim();
    const list=products.filter(p=>p.code.includes(key)||p.name.includes(key));
    el("products").replaceChildren(...list.map(p=>{
        const b=button(p.name+"\n"+money(p.cents)+"　余 "+p.stock,()=>adjust(p,1));
        b.disabled=p.stock<=0;
        return b;
    }));
    return list;
}
async function sync(){
    try{products=(await api("products")).products; catalog();}
    catch(e){info(e.message);}
}
el("login").onsubmit=async e=>{
    e.preventDefault();
    try{
        const auth=await api("login",Object.fromEntries(new FormData(e.target)));
        if(el("account").textContent!==auth.username) {
            cart=[]; held=[]; pending=null; el("receipt").textContent="";
            el("paid").value=""; el("print").hidden=true;
        }
        token=auth.token; el("account").textContent=auth.username;
        el("login").hidden=true; el("pos").hidden=el("exit").hidden=false;
        e.target.reset(); info(""); draw(); await sync();
    }catch(e){info(e.message);}
};
el("exit").onclick=async()=>{
    if(pending) return info("请先重试确认上一笔交易");
    if((cart.length||held.length)&&!confirm("退出将清空订单和挂单，继续？"))return;
    try{await api("logout");}finally{location.reload();}
};
el("sync").onclick=sync;
el("filter").oninput=catalog;
el("filter").onkeydown=e=>{
    if(e.key==="Enter"){
        const list=catalog();
        const p=list.find(i=>i.code===el("filter").value.trim())||(list.length===1?list[0]:null);
        if(p){adjust(p,1);el("filter").value="";catalog();}
    }
};
el("hold").onclick=()=>{
    if(pending||cart.length&&held.length)return info("请先处理当前订单");
    [cart,held]=[held,cart];el("paid").value="";draw();
};
el("pay").onclick=async()=>{
    if(sending)return;
    if(!pending){
        if(!cart.length || !/^\d{1,6}(\.\d{1,2})?$/.test(el("paid").value))return info("请添加商品并输入正确金额");
        const paid=Math.round(Number(el("paid").value)*100);
        if(paid<total()||paid>99999900)return info("付款不足或金额超限");
        pending={items:cart,paid,key:crypto.randomUUID()};
    }
    sending=true;draw();
    try{
        const sale=await api("checkout",pending);
        el("receipt").textContent=["快乐购 · #"+sale.order+"　"+el("account").textContent,
            ...cart.map(p=>p.name+" × "+p.qty+" "+money(p.cents*p.qty)),
            "合计 "+money(sale.total)+"　实收 "+money(pending.paid)+"　找零 "+money(sale.change)].join("\n");
        el("print").hidden=false;cart=[];pending=null;el("paid").value="";
        info("收款已登记");await sync();
    }catch(e){
        if(e.rejected)pending=null;
        info(e.message+(pending?"，请勿重复收款，点击重试原订单":""));await sync();
    }finally{sending=false;draw();}
};
el("print").onclick=()=>window.print();
window.onbeforeunload=e=>{if(pending){e.preventDefault();e.returnValue=true;}};
