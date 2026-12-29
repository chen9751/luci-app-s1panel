'use strict';
'require view';
'require form';
'require fs';
'require poll';
'require uci';
'require rpc';

var service = rpc.declare({
    object: 'service', method: 'list', params: ['name'], expect: { '': {} }
});

var scenes = ['多云 20°','晴天 28°','阴天 17°','雨天 12°','夜间 8°','雪天 −5°'];
function state() {
    return Promise.all([
        L.resolveDefault(service('s1panel'), {}),
        L.resolveDefault(fs.read('/var/run/s1panel/status.json'), '')
    ]).then(function(result) {
        var instances = (result[0].s1panel || {}).instances || {};
        if (!Object.keys(instances).some(function(k) { return instances[k].running; }))
            return '服务未运行';
        var s;
        try { s = JSON.parse(result[1]); }
        catch (e) { return '正在初始化…'; }
        var messages = { pending:'正在获取', ok:'正常', network:'网络请求失败',
            timeout:'请求超时', certificate:'证书验证失败', http:'HTTP 响应异常',
            invalid:'响应不是有效的天气 JSON', fields:'天气字段缺失或类型错误',
            range:'天气数值超出范围', future:'观测时间超前超过 5 分钟，请核对系统时间',
            expired:'观测数据已满 60 分钟，请核对系统时间', stopped:'已停止' };
        var last = s.success ? new Date(s.success * 1000).toLocaleString() : '尚未成功';
        return [ '屏幕 ' + (s.usb === 'ok' ? '已连接' : s.usb === 'pending' ? '正在连接' : '自动重连中 · ' + s.usb),
            '天气 ' + (messages[s.weather] || s.weather),
            s.demo ? '预览中 · ' + scenes[s.demo-1] : '天气读数 ' + (s.valid ? s.temp + '°（天气代码 ' + s.code + '）' : '−−°'),
            '最后成功 ' + last,
            '本次运行　整屏 ' + (s.full||0) + ' 次　局部 ' + (s.partial||0) + ' 次　USB 恢复 ' + (s.recoveries||0) + ' 次' +
                (s.fallback ? '\n局部写入失败，已切换整屏，重启服务后重试局部刷新。' : '') ].join('\n');
    });
}

return view.extend({
    load: function() { return uci.load('s1panel'); },
    render: function() {
        var m = new form.Map('s1panel', 'S1 天气屏',
            '默认每 15 分钟更新，显示内容相同时仅发送心跳。启用后会发送下方坐标，可填写城市中心位置。');
        var s = m.section(form.NamedSection, 'main', 's1panel', '显示设置');
        s.addremove = false;
        s.tab('display', '天气设置');
        s.tab('tuning', '更新与屏幕');
        s.tab('layout', '界面布局');
        var settings = [["icon_scale",90,60,100,"图标缩放（%）"],["icon_x",0,-15,15,"图标左右偏移"],["icon_y",16,-30,30,"图标上下偏移"],["temp_scale",100,70,110,"数字缩放（%）"],["temp_x",0,-15,15,"温度左右偏移"],["temp_y",-16,-30,30,"温度上下偏移"],["gap",4,0,10,"字符间距"],["degree_scale",70,50,100,"度数符号缩放（%）"],["degree_y",0,-10,10,"度数符号上下偏移"]];
        var fields = settings.map(function(a) {
            var o = s.taboption('layout', form.Value, a[0], a[4]);
            o.default = String(a[1]);
            o.rmempty = false;
            o.datatype = 'and(integer,range(' + a[2] + ',' + a[3] + '))';
            o.description = a[2] + ' ～ ' + a[3] + '，默认 ' + a[1] +
                (a[0].endsWith('_x') ? ' px，正值向右' : a[0].endsWith('_y') ? ' px，正值向下' : '');
            return o;
        });
        var reset = s.taboption('layout', form.Button, '_defaults', '布局默认值',
            '仅重置本页布局字段。可先预览，再保存并应用。超出边界时自动限制位置或缩小。');
        reset.inputtitle = '恢复默认布局';
        reset.inputstyle = 'neutral';
        reset.onclick = function() {
            fields.forEach(function(o,i) { o.getUIElement('main').setValue(String(settings[i][1])); });
        };
        var enabled = s.taboption('display', form.Flag, 'enabled', '启用天气屏');
        enabled.rmempty = false;
        enabled.default = '0';
        function coord(key, label, max, sample) {
            var o = s.taboption('display', form.Value, key, label);
            o.placeholder = sample;
            o.depends('enabled', '1');
            o.retain = true;
            o.rmempty = false;
            o.validate = function(id, v) {
                return /^-?(?:\d+(?:\.\d+)?|\.\d+)$/.test(v) && Math.abs(+v) <= max ||
                    '请输入 ' + (-max) + ' 到 ' + max + ' 之间的十进制数';
            };
        }
        coord('latitude','纬度',90,'25.04');
        coord('longitude','经度',180,'102.71');
        var tuning = s;
        function num(key, def, min, max, label) {
            var o = tuning.taboption('tuning', form.Value, key, label);
            o.default = String(def);
            o.rmempty = false;
            o.datatype = 'and(uinteger,range(' + min + ',' + max + '))';
            o.description = '范围 ' + min + '–' + max + '，默认 ' + def;
        }
        num("period", 15, 5, 60, "天气更新间隔（分钟）");
        num("timeout", 10, 5, 60, "请求超时（秒）");
        num("usb_timeout", 2000, 500, 5000, "USB 单包超时（毫秒）");
        num("delay", 1, 0, 10, "启动后等待 USB（秒）");
        num("idle", 1600, 800, 2000, "空闲心跳间隔（毫秒）");
        var partial = tuning.taboption('tuning', form.Flag, 'partial', '局部刷新',
            '仅更新图标和温度变化区域。若有残影或错位可关闭。首次连接与恢复时始终整屏刷新。');
        partial.default = '1';
        partial.rmempty = false;
        var feedback = E('span', { 'aria-live':'polite' });
        var commands = E('div', { 'style':'display:flex;gap:10px;flex-wrap:wrap;align-items:center;margin:12px 0' });
        var scene = E('select', { 'class':'cbi-input-select', 'aria-label':'预览天气', 'style':'width:auto' },
            scenes.map(function(label,i) { return E('option',{value:String(i+1)},label); }));
        function action(label, cmd) {
            var btn = E('button', { 'type':'button', 'class':'cbi-button cbi-button-action' }, label);
            btn.onclick = function() {
                btn.disabled = true;
                service('s1panel').then(function(data) {
                    var instances = (data.s1panel || {}).instances || {};
                    if (!Object.keys(instances).some(function(k) { return instances[k].running; }))
                        throw new Error('请先启用天气屏并保存应用');
                    var request = cmd;
                    if (cmd === 'demo') {
                        var values = fields.map(function(o,i) {
                            var a = settings[i], v = String(o.formvalue('main')).trim();
                            if (!/^-?\d+$/.test(v) || +v<a[2] || +v>a[3])
                                throw new Error(a[4] + ' 请输入 ' + a[2] + ' 至 ' + a[3] + ' 的整数');
                            return Number(v);
                        });
                        request = 'demo:' + scene.value + ',' + values.join(',');
                    }
                    return fs.write('/var/run/s1panel/request', request, 384);
                }).then(function() {
                    feedback.textContent = label + ' · 请求已发送';
                }).catch(function(err) {
                    feedback.textContent = err.message || '操作失败';
                }).finally(function() { window.setTimeout(function() { btn.disabled = false; }, 1500); });
            };
            commands.appendChild(btn);
        }
        action('立即获取天气','fetch');
        commands.appendChild(scene);
        action('预览 20 秒','demo');
        action('结束预览并重绘','redraw');
        commands.appendChild(feedback);
        var output = E('div', { 'style':'white-space:pre-line;line-height:1.9' }, '读取中…');
        return m.render().then(function(node) {
            poll.add(function() {
                return state().then(function(value) { output.textContent = value; });
            }, 5);
            return E('div', {}, [node, E('h3', {}, '运行状态'), output, commands,
                E('p', {}, '预览使用当前填写的布局，20 秒后恢复已保存的设置。满意后点击「保存并应用」。'),
                E('p', {}, [E('a', {href:'https://open-meteo.com/', target:'_blank', rel:'noopener noreferrer'},
                    '天气数据由 Open-Meteo 提供'), ' · ',
                    E('a', {href:'https://creativecommons.org/licenses/by/4.0/'}, 'CC BY 4.0'),
                    ' · 气温取整，天气代码转换为图标'])]);
        });
    }
});
