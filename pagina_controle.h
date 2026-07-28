// Pagina web de CONTROLE do tanque (modo conectado / STA).
// HTML+CSS+JS embutido. Tema institucional (branco / azul-marinho / dourado).
#pragma once

const char PAGINA_CONTROLE[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="pt-br">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no">
<title>Tanque Lagarta</title>
<style>
  :root{
    --navy-dark:#0c2545; --navy:#173a68; --navy-light:#20487f;
    --gold:#f0b93d; --gold-dark:#c99527;
    --text-navy:#15305a; --text-navy-soft:#5b7aa6;
    --blue-a:#4a86e8; --blue-b:#2f63bd; --blue-shadow:#1b3f77;
    --red-a:#e2604a; --red-b:#c1402a; --red-shadow:#7a2418;
  }
  *{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
  body{
    margin:0;font-family:"Segoe UI",system-ui,sans-serif;color:#eef3df;
    background:linear-gradient(180deg,var(--navy-dark) 0%,var(--navy) 45%,var(--navy-light) 100%);
    min-height:100vh;display:flex;flex-direction:column;align-items:center;
    user-select:none;
  }

  /* cabecalho institucional */
  header.escola{
    width:100%;text-align:center;padding:20px 20px 16px;background:#fff;
    border-bottom:4px solid var(--gold);
  }
  header.escola h1{margin:0;font-size:17px;font-weight:700;color:var(--text-navy);line-height:1.35}
  header.escola h2{margin:3px 0 8px;font-size:15px;font-weight:700;color:var(--text-navy)}
  header.escola p{margin:0;font-size:12.5px;font-weight:500;color:var(--text-navy-soft);line-height:1.4}

  /* faixa do tanque */
  .banner{width:100%;text-align:center;padding:26px 20px 18px}
  .banner h1{margin:0;font-size:26px;letter-spacing:3px;text-transform:uppercase;
    color:#fff;font-weight:800}
  .banner h1 span{color:var(--gold)}
  .banner small{display:block;margin-top:6px;font-size:13px;color:#c9d6ea;letter-spacing:.5px}
  .chip{display:inline-block;margin-top:14px;padding:6px 18px;border-radius:30px;
    font-size:12px;font-weight:700;letter-spacing:1px;border:1.5px solid var(--gold);
    color:var(--gold);background:rgba(0,0,0,.15)}
  .chip-ble{display:block;margin:8px auto 0;font-size:10px;padding:4px 12px;opacity:.9;width:fit-content}

  .wrap{width:100%;max-width:430px;padding:6px 16px 26px;display:flex;flex-direction:column;gap:16px}

  /* cartoes brancos */
  .tanque{background:#fff;border:none;border-radius:22px;padding:20px 16px;
    box-shadow:0 10px 22px rgba(0,0,0,.28)}
  .titulo-bloco{font-size:13px;font-weight:700;text-transform:uppercase;letter-spacing:1.3px;
    color:var(--text-navy);margin-bottom:14px;text-align:center}

  /* D-PAD de movimento */
  .dpad{display:grid;grid-template-columns:repeat(3,1fr);gap:12px;justify-items:center}
  .dpad .vazio{visibility:hidden}
  .btn{
    width:100%;border:none;border-radius:14px;cursor:pointer;
    font-size:26px;font-weight:bold;color:#fff;
    background:linear-gradient(180deg,var(--blue-a),var(--blue-b));
    box-shadow:0 5px 0 var(--blue-shadow),0 7px 14px rgba(0,0,0,.25);
    padding:18px 0;transition:transform .05s,box-shadow .05s;
  }
  .btn:active{transform:translateY(4px);box-shadow:0 1px 0 var(--blue-shadow),0 2px 6px rgba(0,0,0,.2)}
  .btn.ativo{background:linear-gradient(180deg,var(--gold),var(--gold-dark));
    box-shadow:0 5px 0 #8a6a1a,0 7px 14px rgba(0,0,0,.25);color:var(--text-navy)}
  .btn.parar{background:linear-gradient(180deg,var(--red-a),var(--red-b));
    box-shadow:0 5px 0 var(--red-shadow),0 7px 14px rgba(0,0,0,.25);color:#fff}
  .btn.parar:active{transform:translateY(4px);box-shadow:0 1px 0 var(--red-shadow),0 2px 6px rgba(0,0,0,.2)}

  /* linha de acoes */
  .linha{display:flex;gap:12px}
  .linha .btn{font-size:15px;letter-spacing:1px;text-transform:uppercase}
  .btn .ico{font-size:22px;display:block}

  /* farol */
  .farol{display:flex;align-items:center;justify-content:center;gap:10px}
  .lampada{width:16px;height:16px;border-radius:50%;background:#3a4a63;
    box-shadow:0 0 0 3px rgba(0,0,0,.15) inset;transition:.2s}
  .lampada.on{background:#fff2a8;box-shadow:0 0 18px 4px #ffe566}

  /* velocidade */
  .vel{display:flex;align-items:center;gap:10px;font-size:13px;color:var(--text-navy)}
  input[type=range]{flex:1;accent-color:var(--gold)}

  .status{text-align:center;font-size:12px;color:#d7e2f2;opacity:.9;padding-bottom:6px}
  .cfg{display:block;text-align:center;margin:2px 0 26px;font-size:12px;
    color:var(--gold);opacity:.9;text-decoration:none}
  .cfg:hover{opacity:1;text-decoration:underline}
</style>
</head>
<body>
  <header class="escola">
    <h1>Prefeitura da Cidade do Rio de Janeiro</h1>
    <h2>Escola GET Prof. Neemias Rodrigues de Mello</h2>
    <p>Professor: Alexandre Magnus &middot; Eletr&ocirc;nica e Sistemas Embarcados</p>
  </header>

  <div class="banner">
    <h1>TANQUE <span>LAGARTA</span></h1>
    <small>&#9881; controle remoto via WiFi</small>
    <span class="chip" id="chip">conectando...</span>
    <span class="chip chip-ble" id="chipBle">&#128309; BLE: --</span>
  </div>

  <div class="wrap">

    <!-- MOVIMENTO -->
    <div class="tanque">
      <div class="titulo-bloco">Movimento das esteiras</div>
      <div class="dpad">
        <div class="vazio"></div>
        <button class="btn mv" data-dir="frente">&#9650;</button>
        <div class="vazio"></div>

        <button class="btn mv" data-dir="esq">&#9664;</button>
        <button class="btn parar" id="btnStop">&#9632;</button>
        <button class="btn mv" data-dir="dir">&#9654;</button>

        <div class="vazio"></div>
        <button class="btn mv" data-dir="tras">&#9660;</button>
        <div class="vazio"></div>
      </div>
    </div>

    <!-- PA (SERVO) -->
    <div class="tanque">
      <div class="titulo-bloco">P&aacute; frontal (servo)</div>
      <div class="linha">
        <button class="btn sv" data-dir="cima"><span class="ico">&#9650;</span>Subir</button>
        <button class="btn sv" data-dir="baixo"><span class="ico">&#9660;</span>Descer</button>
      </div>
    </div>

    <!-- FAROL + VELOCIDADE -->
    <div class="tanque">
      <div class="titulo-bloco">Farol, buzina &amp; pot&ecirc;ncia</div>
      <button class="btn" id="btnFarol" style="width:100%">
        <span class="farol"><span class="lampada" id="lamp"></span> FAROL</span>
      </button>
      <div class="linha" style="margin-top:12px">
        <button class="btn" id="btnBuzina" style="flex:1;font-size:12px">
          <span class="farol">&#127925; MARCHA</span>
        </button>
        <button class="btn" id="btnTema" style="flex:1;font-size:12px">
          <span class="farol">&#127902; TEMA</span>
        </button>
        <button class="btn" id="btnBond" style="flex:1;font-size:12px">
          <span class="farol">&#127911; 007</span>
        </button>
      </div>
      <div class="vel" style="margin-top:14px">
        <span>&#128034;</span>
        <input type="range" id="vel" min="120" max="255" value="220">
        <span>&#128009;</span>
      </div>
    </div>

    <div class="status">
      P&aacute;: <b id="ang">90&deg;</b> &nbsp;|&nbsp; Vel: <b id="velv">220</b>
    </div>
    <a class="cfg" href="/config">&#9881; Configurar / trocar rede WiFi</a>
  </div>

<script>
const enviar = (url) => fetch(url).catch(()=>{});

// ---- MOVIMENTO: segura para mover, solta para parar ----
function liga(el){
  const dir = el.dataset.dir;
  el.classList.add('ativo');
  enviar('/mover?dir='+dir);
}
function desliga(el){
  el.classList.remove('ativo');
  enviar('/mover?dir=parar');
}
document.querySelectorAll('.btn.mv').forEach(el=>{
  // toque (mobile)
  el.addEventListener('touchstart',e=>{e.preventDefault();liga(el);},{passive:false});
  el.addEventListener('touchend',  e=>{e.preventDefault();desliga(el);},{passive:false});
  el.addEventListener('touchcancel',()=>desliga(el));
  // mouse (desktop)
  el.addEventListener('mousedown',()=>liga(el));
  el.addEventListener('mouseup',  ()=>desliga(el));
  el.addEventListener('mouseleave',()=>{if(el.classList.contains('ativo'))desliga(el);});
});
document.getElementById('btnStop').addEventListener('click',()=>enviar('/mover?dir=parar'));

// ---- SERVO DA PA: segura para mover ----
const ang = document.getElementById('ang');
function ligaSv(el){el.classList.add('ativo');enviar('/servo?dir='+el.dataset.dir);}
function desligaSv(el){el.classList.remove('ativo');
  fetch('/servo?dir=parar').then(r=>r.text()).then(a=>ang.textContent=a+'°').catch(()=>{});}
document.querySelectorAll('.btn.sv').forEach(el=>{
  el.addEventListener('touchstart',e=>{e.preventDefault();ligaSv(el);},{passive:false});
  el.addEventListener('touchend',  e=>{e.preventDefault();desligaSv(el);},{passive:false});
  el.addEventListener('touchcancel',()=>desligaSv(el));
  el.addEventListener('mousedown',()=>ligaSv(el));
  el.addEventListener('mouseup',  ()=>desligaSv(el));
  el.addEventListener('mouseleave',()=>{if(el.classList.contains('ativo'))desligaSv(el);});
});

// ---- FAROL ----
const lamp=document.getElementById('lamp');
document.getElementById('btnFarol').addEventListener('click',()=>{
  fetch('/farol').then(r=>r.text()).then(s=>{
    lamp.classList.toggle('on', s==='on');
  });
});

// ---- MUSICAS: Marcha Imperial, Tema Principal e 007 ----
// clique p/ tocar, clique p/ parar. Sao nao-bloqueantes e compartilham o buzzer.
const btnsMus=[
  {el:document.getElementById('btnBuzina'),url:'/buzina',dur:13000},
  {el:document.getElementById('btnTema'),  url:'/tema',  dur:7000},
  {el:document.getElementById('btnBond'),  url:'/bond',  dur:9000},
];
let musTimer=null;
function tocar(item){
  fetch(item.url).then(r=>r.text()).then(s=>{
    btnsMus.forEach(m=>m.el.classList.remove('ativo')); // um buzzer so
    clearTimeout(musTimer);
    if(s==='on'){
      item.el.classList.add('ativo');
      musTimer=setTimeout(()=>item.el.classList.remove('ativo'),item.dur);
    }
  }).catch(()=>{});
}
btnsMus.forEach(m=>m.el.addEventListener('click',()=>tocar(m)));

// ---- VELOCIDADE ----
const vel=document.getElementById('vel'), velv=document.getElementById('velv');
vel.addEventListener('input',()=>{
  velv.textContent=vel.value;
  enviar('/vel?v='+vel.value);
});

// ---- sincroniza estado ao abrir ----
const chip=document.getElementById('chip');
const chipBle=document.getElementById('chipBle');
fetch('/estado').then(r=>r.json()).then(s=>{
  lamp.classList.toggle('on', s.farol);
  ang.textContent=s.pa+'°';
  vel.value=s.vel; velv.textContent=s.vel;
  if(s.modo==='rede') chip.textContent='📶 MODO REDE · '+s.ip;
  else                chip.textContent='📡 MODO AP DIRETO · '+s.ip;
  chipBle.textContent = '🔵 BLE: ' + (s.ble ? 'conectado' : 'aguardando');
}).catch(()=>{chip.textContent='⚠ sem conexao';});

// evita scroll/zoom acidental ao controlar
document.addEventListener('gesturestart',e=>e.preventDefault());
</script>
</body>
</html>
)HTML";
