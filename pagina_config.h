// Portal de CONFIGURACAO de rede (modo AP).
// Permite escolher a rede WiFi, senha e o nome (mDNS) do tanque.
#pragma once

const char PAGINA_CONFIG[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="pt-br">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Configurar Tanque Lagarta</title>
<style>
  :root{
    --navy-dark:#0c2545; --navy:#173a68; --navy-light:#20487f;
    --gold:#f0b93d; --gold-dark:#c99527;
    --text-navy:#15305a; --text-navy-soft:#5b7aa6;
  }
  *{box-sizing:border-box}
  body{margin:0;font-family:"Segoe UI",system-ui,sans-serif;color:#eef3df;
    background:linear-gradient(180deg,var(--navy-dark) 0%,var(--navy) 45%,var(--navy-light) 100%);
    min-height:100vh;padding:18px}
  .card{max-width:420px;margin:0 auto;background:#fff;border:none;
    border-radius:22px;padding:22px 20px;box-shadow:0 10px 22px rgba(0,0,0,.28);color:var(--text-navy)}
  h1{margin:0 0 4px;font-size:20px;text-transform:uppercase;letter-spacing:2px;color:var(--text-navy)}
  h1 span{color:var(--gold-dark)}
  p.sub{margin:0 0 16px;font-size:13px;color:var(--text-navy-soft)}
  label{display:block;font-size:12px;text-transform:uppercase;letter-spacing:1px;
    margin:14px 0 6px;color:var(--text-navy-soft)}
  input,select{width:100%;padding:12px;border-radius:10px;border:2px solid #d7e0ef;
    background:#f4f7fc;color:var(--text-navy);font-size:15px}
  input:focus,select:focus{outline:none;border-color:var(--gold)}
  .redes{margin-top:8px;max-height:170px;overflow:auto;border-radius:10px}
  .rede{display:flex;justify-content:space-between;align-items:center;
    padding:10px 12px;background:#f4f7fc;border:1px solid #e2e8f4;cursor:pointer}
  .rede:hover{background:#e9eefa}
  .rede b{font-weight:600}
  .sig{font-size:12px;color:var(--text-navy-soft)}
  button.ok{width:100%;margin-top:20px;padding:14px;border:none;border-radius:12px;
    font-size:16px;font-weight:bold;text-transform:uppercase;letter-spacing:1px;
    color:var(--text-navy);background:linear-gradient(180deg,var(--gold),var(--gold-dark));cursor:pointer;
    box-shadow:0 5px 0 #8a6a1a}
  button.ok:active{transform:translateY(3px);box-shadow:0 2px 0 #8a6a1a}
  .scan{font-size:12px;color:var(--navy);cursor:pointer;text-decoration:underline;float:right}
  .dica{font-size:11px;color:var(--text-navy-soft);margin-top:4px}
</style>
</head>
<body>
  <div class="card">
    <h1>TANQUE <span>LAGARTA</span></h1>
    <p class="sub">&#128295; Configuracao inicial de rede</p>

    <label>Redes encontradas <span class="scan" onclick="scan()">&#8635; atualizar</span></label>
    <div class="redes" id="redes">Procurando redes...</div>

    <form action="/salvar" method="get">
      <label>Rede (SSID)</label>
      <input name="ssid" id="ssid" placeholder="Nome da rede WiFi" required>

      <label>Senha</label>
      <input name="senha" id="senha" type="password" placeholder="Senha do WiFi">

      <label>Nome do tanque (mDNS)</label>
      <input name="host" id="host" value="tanque" pattern="[a-zA-Z0-9-]+" required>
      <div class="dica">Acesse depois por: http://<b id="prev">tanque</b>.local</div>

      <button class="ok" type="submit">Salvar e conectar</button>
    </form>
    <a href="/" style="display:block;text-align:center;margin-top:14px;font-size:12px;color:var(--navy)">&#127993; voltar ao controle</a>
  </div>

<script>
function icone(rssi){
  if(rssi>=-55) return '&#9608;&#9608;&#9608;';
  if(rssi>=-70) return '&#9608;&#9608;';
  return '&#9608;';
}
function scan(){
  const box=document.getElementById('redes');
  box.innerHTML='Procurando redes...';
  fetch('/scan').then(r=>r.json()).then(list=>{
    if(!list.length){box.innerHTML='Nenhuma rede encontrada.';return;}
    box.innerHTML='';
    list.sort((a,b)=>b.rssi-a.rssi).forEach(n=>{
      const d=document.createElement('div');
      d.className='rede';
      d.innerHTML='<b>'+(n.lock?'&#128274; ':'')+n.ssid+'</b><span class="sig">'+icone(n.rssi)+'</span>';
      d.onclick=()=>{document.getElementById('ssid').value=n.ssid;
        document.getElementById('senha').focus();};
      box.appendChild(d);
    });
  }).catch(()=>box.innerHTML='Erro ao buscar redes.');
}
document.getElementById('host').addEventListener('input',e=>{
  document.getElementById('prev').textContent=e.target.value||'tanque';
});
scan();
</script>
</body>
</html>
)HTML";
