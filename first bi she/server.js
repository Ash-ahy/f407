const express = require('express');
const app = express();
const path = require('path');
const fs = require('fs');
const mqtt = require('mqtt');
const bodyParser = require('body-parser');
const mongoose = require('mongoose');
app.use(bodyParser.json());

// ========== MongoDB 连接 ==========
const MONGO_URI = process.env.MONGO_URI || 'mongodb://127.0.0.1:27017/smart_home_monitor';
mongoose.connect(MONGO_URI, { dbName: 'smart_home_monitor' }).then(() => {
    console.log('MongoDB connected');
}).catch(err => {
    console.error('MongoDB connection error:', err.message);
});

// 传感器数据模型（与 mqtt2json.js 写入结构匹配的最小子集）
const SensorDataSchema = new mongoose.Schema({
    time: String,
    temperature: Number,
    humidity: Number,
    light: Number,
    envScore: Number,
    createdAtLocal: String,
    updatedAtLocal: String,
}, { timestamps: false, collection: 'sensor_data' });

const SensorData = mongoose.models.SensorData || mongoose.model('SensorData', SensorDataSchema);

// ========== MQTT客户端全局复用 ==========
const mqttClient = mqtt.connect('mqtt://broker.emqx.io', {
    clientId: 'web-server-' + Math.random().toString(16).substr(2, 8)
});

// 记录等待响应的Promise
let ledWaiters = [];
let buzzerWaiters = [];
let acWaiters = [];
let screenWaiters = [];
let acState = 'off'; // 缓存空调状态：on/off
let screenState = 'off'; // 缓存屏幕状态：on/off

// 订阅开发板的执行结果主题
mqttClient.on('connect', function () {
    console.log('后端MQTT连接成功 - 连接到 broker.emqx.io');
    mqttClient.subscribe('rtt-led-result');
    mqttClient.subscribe('rtt-buzzer-result');
    mqttClient.subscribe('rtt-ac-result');      // 设备执行结果
    mqttClient.subscribe('rtt-ac-state');       // 设备主动上报当前状态
    mqttClient.subscribe('rtt-screen-result123'); // 屏幕控制结果
});

mqttClient.on('error', function (error) {
    console.error('后端MQTT连接错误:', error);
});

mqttClient.on('message', function (topic, message) {
    console.log('收到MQTT消息:', topic, message.toString());
    try {
        const data = JSON.parse(message.toString());
        if (topic === 'rtt-led-result') {
            // 通知所有等待LED结果的请求
            ledWaiters.forEach(resolve => resolve(data));
            ledWaiters = [];
        } else if (topic === 'rtt-buzzer-result') {
            // 通知所有等待蜂鸣器结果的请求
            buzzerWaiters.forEach(resolve => resolve(data));
            buzzerWaiters = [];
        } else if (topic === 'rtt-ac-result') {
            // 设备执行空调开/关的应答
            if (data && (data.result === 'on' || data.result === 'off')) {
                acState = data.result;
            }
            acWaiters.forEach(resolve => resolve(data));
            acWaiters = [];
        } else if (topic === 'rtt-ac-state') {
            // 设备主动上报当前空调状态
            if (data && (data.state === 'on' || data.state === 'off')) {
                acState = data.state;
            }
        } else if (topic === 'rtt-screen-result123') {
            // 设备执行屏幕控制的应答
            if (data && (data.result === 'on' || data.result === 'off')) {
                screenState = data.result;
            }
            screenWaiters.forEach(resolve => resolve(data));
            screenWaiters = [];
        }
    } catch (e) {
        console.error('解析MQTT消息失败:', e);
    }
});

// 闹铃状态缓存
let alarmInfo = { set: false, time: '' };
let alarmTimeout = null;

// 静态托管当前目录下的所有文件（包括 index.html、data.json）
app.use(express.static(path.join(__dirname)));

// 单独处理 /data.json 路由，确保返回最新数据
app.get('/data.json', (req, res) => {
    fs.readFile(path.join(__dirname, 'data.json'), 'utf8', (err, data) => {
        if (err) {
            res.json({ temp: '--', humi: '--' });
        } else {
            res.type('json').send(data);
        }
    });
});

app.get('/led', (req, res) => {
    const state = req.query.state;
    if (state === 'manual' || state === 'auto') {
        mqttClient.publish('rtt-led-control', state, () => {
            res.json({ success: true, msg: 'LED模式已切换为' + (state === 'manual' ? '手动' : '自动') });
        });
        return;
    }
    // 发送控制命令
    mqttClient.publish('rtt-led-control', state, () => {
        // 等待开发板返回结果
        const waiter = new Promise((resolve, reject) => {
            const timeout = setTimeout(() => {
                reject(new Error('开发板无响应'));
            }, 3000);
            ledWaiters.push((result) => {
                clearTimeout(timeout);
                resolve(result);
            });
        });
        waiter.then(result => {
            res.json({ success: true, msg: 'LED已' + (result.result === 'on' ? '打开' : '关闭') });
        }).catch(() => {
            res.json({ success: false, msg: '开发板无响应' });
        });
    });
});

app.get('/buzzer', (req, res) => {
    const state = req.query.state;
    if (state === 'manual' || state === 'auto') {
        mqttClient.publish('rtt-buzzer-control', state, () => {
            res.json({ success: true, msg: '蜂鸣器模式已切换为' + (state === 'manual' ? '手动' : '自动') });
        });
        return;
    }
    // 发送控制命令
    mqttClient.publish('rtt-buzzer-control', state, () => {
        // 等待开发板返回结果
        const waiter = new Promise((resolve, reject) => {
            const timeout = setTimeout(() => {
                reject(new Error('开发板无响应'));
            }, 3000);
            buzzerWaiters.push((result) => {
                clearTimeout(timeout);
                resolve(result);
            });
        });
        waiter.then(result => {
            res.json({ success: true, msg: '蜂鸣器已' + (result.result === 'on' ? '打开' : '关闭') });
        }).catch(() => {
            res.json({ success: false, msg: '开发板无响应' });
        });
    });
});

// ================== 空调（步进电机）控制 ==================
// 语义：on -> 正转500步；off -> 反转500步；设备应在完成后回复 rtt-ac-result
app.get('/ac', (req, res) => {
    const state = (req.query.state || '').toLowerCase(); // on/off
    if (state !== 'on' && state !== 'off') {
        res.json({ success: false, msg: '参数错误，需传 state=on/off' });
        return;
    }
    // 发布到设备
    mqttClient.publish('rtt-ac-control', JSON.stringify({ cmd: state }), () => {
        // 等待设备执行结果
        const waiter = new Promise((resolve, reject) => {
            const timeout = setTimeout(() => {
                reject(new Error('开发板无响应'));
            }, 5000);
            acWaiters.push((result) => {
                clearTimeout(timeout);
                resolve(result);
            });
        });
        waiter.then(result => {
            acState = (result && (result.result === 'on' || result.result === 'off')) ? result.result : acState;
            res.json({ success: true, state: acState, msg: '空调已' + (acState === 'on' ? '打开' : '关闭') });
        }).catch(() => {
            res.json({ success: false, state: acState, msg: '开发板无响应' });
        });
    });
});

// 获取空调状态
app.get('/ac_status', (req, res) => {
    res.json({ state: acState });
});

// ================== 屏幕控制 ==================
app.get('/screen', (req, res) => {
    const state = (req.query.state || '').toLowerCase(); // on/off
    if (state !== 'on' && state !== 'off') {
        res.json({ success: false, msg: '参数错误，需传 state=on/off' });
        return;
    }
    // 发布到设备
    mqttClient.publish('rtt-screen-control123', state, () => {
        // 等待设备执行结果
        const waiter = new Promise((resolve, reject) => {
            const timeout = setTimeout(() => {
                reject(new Error('开发板无响应'));
            }, 3000);
            screenWaiters.push((result) => {
                clearTimeout(timeout);
                resolve(result);
            });
        });
        waiter.then(result => {
            screenState = (result && (result.result === 'on' || result.result === 'off')) ? result.result : screenState;
            res.json({ success: true, state: screenState, msg: '屏幕已' + (screenState === 'on' ? '打开' : '关闭') });
        }).catch(() => {
            res.json({ success: false, state: screenState, msg: '开发板无响应' });
        });
    });
});

// 获取屏幕状态
app.get('/screen_status', (req, res) => {
    res.json({ state: screenState });
});

app.get('/alarm', (req, res) => {
    if (req.query.cancel) {
        alarmInfo = { set: false, time: '' };
        if (alarmTimeout) clearTimeout(alarmTimeout);
        mqttClient.publish('rtt-alarm-ring', JSON.stringify({ ring: false }));
        res.json({ success: true, msg: '闹铃已取消' });
        return;
    }
    const hour = parseInt(req.query.hour);
    const minute = parseInt(req.query.minute);
    if (!isNaN(hour) && !isNaN(minute)) {
        alarmInfo = { set: true, time: `${hour.toString().padStart(2, '0')}:${minute.toString().padStart(2, '0')}` };
        if (alarmTimeout) clearTimeout(alarmTimeout);
        // 计算距离目标时间的毫秒数
        const now = new Date();
        let target = new Date();
        target.setHours(hour, minute, 0, 0);
        if (target <= now) target.setDate(target.getDate() + 1); // 如果已过，设为明天
        const delay = target - now;
        alarmTimeout = setTimeout(() => {
            mqttClient.publish('rtt-alarm-ring', JSON.stringify({ ring: true }));
            alarmInfo = { set: false, time: '' };
        }, delay);
        res.json({ success: true, msg: `闹铃已设置为${alarmInfo.time}` });
    } else {
        res.json({ success: false, msg: '参数错误' });
    }
});

app.get('/alarm_status', (req, res) => {
    res.json(alarmInfo);
});


// 导出历史数据接口（无需登录）
app.get('/export', async (req, res) => {
    try {
        // 允许通过查询参数限制导出数量，例如 /export?limit=500
        const limit = Math.min(parseInt(req.query.limit) || 0, 10000) || undefined;
        const docs = await SensorData.find({}, { time: 1, temperature: 1, humidity: 1, light: 1, envScore: 1, _id: 0 })
            .sort({ _id: 1 })
            .limit(limit || 0)
            .lean();

        let csv = 'time,temperature,humidity,light,envScore\n';
        if (docs && docs.length > 0) {
            for (const item of docs) {
                // time 字段现在已经是完整的日期时间格式
                const timeStr = item.time || '';
                const temp = (typeof item.temperature === 'number') ? item.temperature : '';
                const humi = (typeof item.humidity === 'number') ? item.humidity : '';
                const light = (typeof item.light === 'number') ? item.light : '';
                const score = (typeof item.envScore === 'number') ? item.envScore : '';
                csv += `${timeStr},${temp},${humi},${light},${score}\n`;
            }
        }

        res.setHeader('Content-Disposition', 'attachment; filename="history.csv"');
        res.setHeader('Content-Type', 'text/csv; charset=UTF-8');
        res.send('\uFEFF' + csv);
    } catch (err) {
        console.error('Export error:', err && err.message);
        res.status(500).send('导出失败');
    }
});

// 根据data.json最后一条数据的时间判断设备是否在线
const TIME_THRESHOLD = 5; // 秒
app.get('/sensor_status', (req, res) => {
    fs.readFile(path.join(__dirname, 'data.json'), 'utf8', (err, data) => {
        if (err) {
            return res.json({ online: false });
        }
        try {
            const json = JSON.parse(data);
            if (json.history && json.history.length > 0) {
                const last = json.history[json.history.length - 1];
                const now = new Date();
                let lastDate;
                
                // 使用新时间格式: "2025/01/12 14:30:25"
                lastDate = new Date(last.time);
                
                const diff = (now - lastDate) / 1000;
                const isOnline = diff < TIME_THRESHOLD;
                
                console.log('设备状态检查:', {
                    lastTime: last.time,
                    lastDate: lastDate,
                    now: now,
                    diff: diff,
                    isOnline: isOnline
                });
                
                res.json({ online: isOnline });
            } else {
                res.json({ online: false });
            }
        } catch (e) {
            res.json({ online: false });
        }
    });
});

const PORT = 3000;
app.listen(PORT, () => {
    console.log(`Web server running at http://localhost:${PORT}`);
});