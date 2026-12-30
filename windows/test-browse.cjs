const assert = require('node:assert/strict');
const vm = require('node:vm');
const read = file => require('fs').readFileSync(__dirname + '/browse/' + file, 'utf8');
let listener, accept = false, fail = false, current;
const tab = {id:1, active:true, url:'https://example.org/page?q=1#fragment'};
const pages = [], closed = [], opened = [], files = [];
const chrome = {
    commands:{onCommand:{addListener(fn){listener = fn}}},
    tabs:{
        get:async () => current,
        create:async ({url}) => opened.push(new URL(url)),
        remove:async id => closed.push(id)
    },
    scripting:{executeScript:async options => {
        if (options.files) return files.push(...options.files);
        return [{result: options.func(...options.args)}];
    }},
    bookmarks:{
        search:async () => [],
        create:async item => {
            if (!item.url) return {id:'folder'};
            if (fail) throw Error('write failed');
            pages.push(item);
        },
        getChildren:async () => pages
    }
};
vm.runInNewContext(read('background.js'), {
    chrome, URL, URLSearchParams, location:{href:tab.url}, confirm:()=>accept
});
(async () => {
    current = tab;
    await listener('reader', {...tab, incognito:true});
    await listener('reader', {...tab, url:'file:///abc'});
    await listener('reader', {id:1});
    assert.deepEqual(files,['reader.js']);
    await listener('translate', tab);
    assert.equal(opened.length,0);
    accept = true;
    await listener('translate', tab);
    assert.equal(opened[0].searchParams.get('u'),tab.url.split('#')[0]);
    assert.equal(opened[0].hostname,'translate.google.com');
    fail = true;
    await listener('later',tab);
    assert.equal(closed.length,0);
    fail = false;
    for (const change of [{pinned:true},{active:false},{url:'https://example.net'}]) {
        current = {...tab,...change};
        await listener('later',tab);
    }
    assert.equal(closed.length,0);
    current = tab;
    await listener('later',tab);
    assert.equal(pages.length,1);
    assert.equal(pages[0].url,tab.url);
    assert.deepEqual(closed,[1]);
    console.log('Browse tests passed');
})();
