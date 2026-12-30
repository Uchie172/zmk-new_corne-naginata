(() => {
    if (globalThis.sadieReader?.isConnected) {
        globalThis.sadieReader.close();
        return;
    }
    const root = document.querySelector("article") || document.querySelector("main, [role=main]") || document.body;
    const text = root?.innerText?.trim();
    if (!text) return;
    const panel = document.createElement("dialog");
    globalThis.sadieReader = panel;
    panel.style.cssText = "all:initial;position:fixed;inset:0;margin:auto;width:100vw;height:100vh;overflow:auto;background:#faf8f2;color:#21262c;display:block";
    const host = document.createElement("div");
    panel.append(host);
    const shadow = host.attachShadow({mode: "closed"});
    const style = document.createElement("style");
    style.textContent = "article{max-width:38em;margin:auto;padding:2rem 6vw 15vh;font:20px/1.95 system-ui;white-space:pre-wrap;overflow-wrap:anywhere} button{position:sticky;top:12px;display:block;margin:12px 16px 0 auto;border:1px solid #888;border-radius:24px;background:white;color:#222;padding:8px 16px;cursor:pointer}";
    const close = document.createElement("button");
    close.textContent = "閉じる ×";
    close.onclick = () => panel.close();
    const body = document.createElement("article");
    body.textContent = text;
    shadow.append(style, close, body);
    panel.addEventListener("close", () => panel.remove(), {once:true});
    document.documentElement.append(panel);
    panel.showModal();
})();
