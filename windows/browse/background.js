const api = globalThis.browser ?? chrome;
const folderName = "Sadie Read Later";
const pending = new Set();

async function savePage(tab) {
    const folders = await api.bookmarks.search({title: folderName});
    let folder = folders.find(item => !item.url && item.title === folderName && !item.unmodifiable);
    if (!folder) folder = await api.bookmarks.create({title: folderName});
    const pages = await api.bookmarks.getChildren(folder.id);
    if (!pages.some(item => item.url === tab.url)) {
        await api.bookmarks.create({parentId: folder.id, title: tab.title || tab.url, url: tab.url});
    }
    // Never close a pinned tab or a tab that changed while saving.
    const current = await api.tabs.get(tab.id);
    if (current.active && !current.pinned && !current.pendingUrl && current.url === tab.url) {
        await api.tabs.remove(tab.id);
    }
}

async function command(name, tab) {
    if (!tab?.url || tab.incognito || !tab.active || pending.has(tab.id)) return;
    const url = new URL(tab.url);
    if (!["http:", "https:"].includes(url.protocol) || url.username || url.password) return;
    pending.add(tab.id);
    try {
        const target = {tabId: tab.id};
        if (name === "reader") {
            await api.scripting.executeScript({target, files: ["reader.js"]});
        } else if (name === "translate") {
            url.hash = "";
            const [reply] = await api.scripting.executeScript({
                target, args: [url.href],
                func: address => location.href.split("#")[0] === address &&
                    confirm("以下のURLをGoogle翻訳に送信し、日本語で開きますか？\n社内・非公開ページはキャンセルしてください。\n\n" + address)
            });
            if (reply?.result === true) {
                const dest = new URL("https://translate.google.com/translate");
                dest.search = new URLSearchParams({sl: "auto", tl: "ja", u: url.href});
                await api.tabs.create({url: dest.href});
            }
        } else if (name === "later") {
            await savePage(tab);
        }
    } finally {
        pending.delete(tab.id);
    }
}

api.commands.onCommand.addListener(async (name, tab) => {
    try {
        if (!tab) [tab] = await api.tabs.query({active: true, lastFocusedWindow: true});
        else if (!tab.url) tab = await api.tabs.get(tab.id);
        await command(name, tab);
    } catch (error) {
        console.warn("Sadie Browse", name, error.message);
    }
});
