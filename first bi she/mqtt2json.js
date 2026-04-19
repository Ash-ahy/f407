const mqtt = require('mqtt');
const fs = require('fs');
const mongoose = require('mongoose');
const client  = mqtt.connect('mqtt://broker.emqx.io');

// ========== 持久化历史数据 ========== 
const HISTORY_MAX = 50; // 只保留50条
let history = [];
const DATA_PATH = './data.json';
// 启动时尝试加载历史
try {
  if (fs.existsSync(DATA_PATH)) {
    const old = JSON.parse(fs.readFileSync(DATA_PATH, 'utf8'));
    if (Array.isArray(old.history)) {
      history = old.history;
    }
  }
} catch (e) {
  history = [];
}

// ========== MongoDB 连接与模型 ==========
const MONGO_URI = process.env.MONGO_URI || 'mongodb://127.0.0.1:27017/smart_home_monitor';
mongoose.connect(MONGO_URI, { dbName: 'smart_home_monitor' }).then(() => {
  console.log('MongoDB connected (mqtt2json)');
}).catch(err => {
  console.error('MongoDB connection error (mqtt2json):', err.message);
});

const SensorDataSchema = new mongoose.Schema({
  time: String,  // 完整的时间字符串，包含年月日
  temperature: Number,
  humidity: Number,
  light: Number,
  envScore: Number,
}, { timestamps: false, collection: 'sensor_data' });

const SensorData = mongoose.models.SensorData || mongoose.model('SensorData', SensorDataSchema);

client.on('connect', function () {
  console.log('Connected to MQTT broker');
  client.subscribe('rtt-pub3090547749', function (err) {
    if (!err) {
      console.log('Subscribed to rtt-pub3090547749');
    } else {
      console.log('Subscribe error:', err);
    }
  });
});

client.on('message', function (topic, message) {
  console.log('Received message:', message.toString());
  try {
    const data = JSON.parse(message.toString());
    // 统一使用中国时区时间（Asia/Shanghai），包含年月日
    data.time = new Date().toLocaleString('zh-CN', { 
      year: 'numeric',
      month: '2-digit', 
      day: '2-digit',
      hour: '2-digit',
      minute: '2-digit',
      second: '2-digit',
      hour12: false, 
      timeZone: 'Asia/Shanghai' 
    });
    // 维护历史
    history.push({
      time: data.time,
      temperature: data.temperature,
      humidity: data.humidity,
      light: data.light,
      envScore: data.envScore
    });
    if (history.length > HISTORY_MAX) history = history.slice(-HISTORY_MAX); // 只保留最新50条
    data.history = history;
    fs.writeFileSync(DATA_PATH, JSON.stringify(data)); // 持久化到文件
    // 持久化到 MongoDB（独立记录每条）
    SensorData.create({
      time: data.time,  // 现在包含完整的年月日时间
      temperature: data.temperature,
      humidity: data.humidity,
      light: data.light,
      envScore: data.envScore
    }).catch(err => {
      console.error('MongoDB insert error:', err && err.message);
    });
    console.log('Data updated:', data);
  } catch (e) {
    console.log('Invalid message:', message.toString());
  }
});