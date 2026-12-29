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
        return [ '屏幕 ' + (s.usb === 'ok' ? '已连接' : s.usb),
            '天气 ' + (messages[s.weather] || s.weather),
            '当前显示数据 ' + (s.valid ? s.temp + '°（天气代码 ' + s.code + '）' : '−−°'),
            '最后成功 ' + last ].join('\n');
    });
}

return view.extend({
    load: function() { return uci.load('s1panel'); },
    render: function() {
        var m = new form.Map('s1panel', 'S1 天气屏',
            '每 15 分钟向 Open-Meteo 请求当前天气。启用后会发送下方坐标，可填写城市中心位置。');
        var s = m.section(form.NamedSection, 'main', 's1panel', '显示设置');
        s.addremove = false;
        var enabled = s.option(form.Flag, 'enabled', '启用天气屏');
        enabled.rmempty = false;
        enabled.default = '0';
        function coord(key, label, max, sample) {
            var o = s.option(form.Value, key, label);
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
        var output = E('div', { 'style':'white-space:pre-line;line-height:1.9' }, '读取中…');
        return m.render().then(function(node) {
            poll.add(function() {
                return state().then(function(value) { output.textContent = value; });
            }, 5);
            return E('div', {}, [node, E('h3', {}, '运行状态'), output,
                E('p', {}, [E('a', {href:'https://open-meteo.com/', target:'_blank', rel:'noopener noreferrer'},
                    '天气数据由 Open-Meteo 提供'), ' · ',
                    E('a', {href:'https://creativecommons.org/licenses/by/4.0/'}, 'CC BY 4.0'),
                    ' · 气温取整，天气代码转换为图标'])]);
        });
    }
});
