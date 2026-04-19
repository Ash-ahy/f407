let chart;
let tempData = [];
let humiData = [];
let labels = [];
let ledManual = false;
let buzzerManual = false;
let alarmTime = '';
let alarmSet = false;
let acState = 'off';
let screenState = 'off';

// 注意：现在通过后端服务器转发MQTT消息，不需要直接的MQTT连接

function updateTime() {
  document.getElementById('now-time').textContent = new Date().toLocaleString();
}
setInterval(updateTime, 1000);
updateTime();

function showOfflineData() {
  document.getElementById('temp').textContent = '--';
  document.getElementById('humi').textContent = '--';
  document.getElementById('temp-time').textContent = '--:--:--';
  document.getElementById('humi-time').textContent = '--:--:--';
  document.getElementById('buzzer').textContent = '--';
  document.getElementById('light').textContent = '--';
  document.getElementById('score').textContent = '--';
  document.getElementById('alert').style.display = 'none';
  document.getElementById('temp-card').classList.remove('alert-card');
  document.getElementById('humi-card').classList.remove('alert-card');
}

function fetchData() {
  fetch('/sensor_status')
    .then(res => res.json())
    .then(status => {
      const el = document.getElementById('sensor-status');
      if (!status.online) {
        el.textContent = '离线';
        el.className = 'value offline';
        showOfflineData();
        return;
      }
      el.textContent = '在线';
      el.className = 'value online';
      fetch('data.json?_=' + Date.now())
        .then(res => res.json())
        .then(data => {
          document.getElementById('temp').textContent = data.temperature + ' °C';
          document.getElementById('humi').textContent = data.humidity + ' %';
          document.getElementById('temp-time').textContent = data.time || '--:--:--';
          document.getElementById('humi-time').textContent = data.time || '--:--:--';
          document.getElementById('buzzer').textContent = (data.buzzer === 'on' ? '开' : (data.buzzer === 'off' ? '关' : '--'));
          document.getElementById('light').textContent = (typeof data.light === 'number' ? data.light.toFixed(2) + ' V' : '--');
          // 空调状态从后端拉取
          fetch('/ac_status?_=' + Date.now())
            .then(res => res.json())
            .then(s => {
              acState = (s && s.state) || 'off';
              const el = document.getElementById('ac-state');
              if (el) el.textContent = (acState === 'on' ? '开' : '关');
              const btn = document.getElementById('ac-toggle-btn');
              if (btn) btn.textContent = (acState === 'on' ? '关闭空调' : '打开空调');
            });

          // 屏幕状态从后端拉取
          fetch('/screen_status?_=' + Date.now())
            .then(res => res.json())
            .then(s => {
              screenState = (s && s.state) || 'off';
              const el = document.getElementById('screen-state');
              if (el) el.textContent = (screenState === 'on' ? '开' : '关');
              const btn = document.getElementById('screen-toggle-btn');
              if (btn) btn.textContent = (screenState === 'on' ? '关闭屏幕' : '打开屏幕');
            });


          // 报警规则
          let alertMsg = '';
          let alert = false;
          if (data.temperature > 30) {
            alertMsg += '温度过高！';
            alert = true;
          }
          if (data.temperature < 10) {
            alertMsg += '温度过低！';
            alert = true;
          }
          if (data.humidity > 80) {
            alertMsg += '湿度过高！';
            alert = true;
          }
          if (data.humidity < 30) {
            alertMsg += '湿度过低！';
            alert = true;
          }
          if (alert) {
            document.getElementById('alert').style.display = '';
            document.getElementById('alert-msg').textContent = alertMsg;
            document.getElementById('temp-card').classList.add('alert-card');
            document.getElementById('humi-card').classList.add('alert-card');
          } else {
            document.getElementById('alert').style.display = 'none';
            document.getElementById('temp-card').classList.remove('alert-card');
            document.getElementById('humi-card').classList.remove('alert-card');
          }

          // 直接显示设备端计算的环境评分
          document.getElementById('score').textContent = data.envScore !== undefined ? data.envScore : '--';

          updateChart(data);
        });
    });
}

function updateChart(data) {
  if (!data.history) return;
  labels = data.history.map(item => item.time);
  tempData = data.history.map(item => item.temperature);
  humiData = data.history.map(item => item.humidity);
  // 直接用history里的envScore
  let scoreHistory = data.history.map(item => item.envScore !== undefined ? item.envScore : null);

  if (!chart) {
    const ctx = document.getElementById('historyChart').getContext('2d');
    chart = new Chart(ctx, {
      type: 'line',
      data: {
        labels: labels,
        datasets: [
          { label: '温度(°C)', data: tempData, borderColor: '#e57373', backgroundColor: 'rgba(229,115,115,0.1)', fill: true, tension: 0.3 },
          { label: '湿度(%)', data: humiData, borderColor: '#64b5f6', backgroundColor: 'rgba(100,181,246,0.1)', fill: true, tension: 0.3 },
          { label: '环境评分', data: scoreHistory, borderColor: '#81c784', backgroundColor: 'rgba(129,199,132,0.1)', fill: true, tension: 0.3, yAxisID: 'y2' }
        ]
      },
      options: {
        responsive: true,
        plugins: {
          legend: { display: true, position: 'top' }
        },
        scales: {
          y: { beginAtZero: true, title: { display: true, text: '温湿度' } },
          y2: {
            beginAtZero: true,
            position: 'right',
            min: 0,
            max: 100,
            title: { display: true, text: '评分' },
            grid: { drawOnChartArea: false }
          }
        }
      }
    });
  } else {
    chart.data.labels = labels;
    chart.data.datasets[0].data = tempData;
    chart.data.datasets[1].data = humiData;
    chart.data.datasets[2].data = scoreHistory;
    chart.update();
  }
}

function controlLED(state) {
  fetch('/led?state=' + state)
    .then(res => res.json())
    .then(data => alert(data.msg));
}

function controlBuzzer(state) {
  fetch('/buzzer?state=' + state)
    .then(res => res.json())
    .then(data => alert(data.msg));
}

function exportData() {
  window.location.href = '/export';
}

// ================== 空调（步进电机）控制 ==================
function toggleAC() {
  const next = (acState === 'on') ? 'off' : 'on';
  fetch('/ac?state=' + next)
    .then(res => res.json())
    .then(data => {
      if (data && data.success) {
        acState = data.state;
        const el = document.getElementById('ac-state');
        if (el) el.textContent = (acState === 'on' ? '开' : '关');
        const btn = document.getElementById('ac-toggle-btn');
        if (btn) btn.textContent = (acState === 'on' ? '关闭空调' : '打开空调');
        alert('空调已' + (acState === 'on' ? '打开（正转500步）' : '关闭（反转500步）'));
      } else {
        alert((data && data.msg) || '操作失败');
      }
    })
    .catch(() => alert('网络错误'));
}

// ================== 屏幕控制 ==================
function toggleScreen() {
  const next = (screenState === 'on') ? 'off' : 'on';
  fetch('/screen?state=' + next)
    .then(res => res.json())
    .then(data => {
      if (data && data.success) {
        screenState = data.state;
        const el = document.getElementById('screen-state');
        if (el) el.textContent = (screenState === 'on' ? '开' : '关');
        const btn = document.getElementById('screen-toggle-btn');
        if (btn) btn.textContent = (screenState === 'on' ? '关闭屏幕' : '打开屏幕');
        alert('屏幕已' + (screenState === 'on' ? '打开（继电器开启）' : '关闭（继电器关闭）'));
      } else {
        alert((data && data.msg) || '操作失败');
      }
    })
    .catch(() => alert('网络错误'));
}

function toggleLedMode() {
  ledManual = !ledManual;
  document.getElementById('led-mode-btn').textContent = ledManual ? 'LED手动' : 'LED自动';
  document.getElementById('led-on-btn').disabled = !ledManual;
  document.getElementById('led-off-btn').disabled = !ledManual;
  // 通知后端/设备
  fetch('/led?state=' + (ledManual ? 'manual' : 'auto'));
}

function toggleBuzzerMode() {
  buzzerManual = !buzzerManual;
  document.getElementById('buzzer-mode-btn').textContent = buzzerManual ? '蜂鸣器手动' : '蜂鸣器自动';
  document.getElementById('buzzer-on-btn').disabled = !buzzerManual;
  document.getElementById('buzzer-off-btn').disabled = !buzzerManual;
  // 通知后端/设备
  fetch('/buzzer?state=' + (buzzerManual ? 'manual' : 'auto'));
}

function setAlarm() {
  const time = document.getElementById('alarm-time').value;
  if (!time) { alert('请选择时间'); return; }
  const [hour, minute] = time.split(':');
  fetch(`/alarm?hour=${hour}&minute=${minute}`)
    .then(res => res.json())
    .then(data => {
      alarmSet = true;
      alarmTime = time;
      document.getElementById('alarm-status').textContent = `已设置：${time}`;
      alert(data.msg || '闹铃已设置');
    });
}

function cancelAlarm() {
  fetch('/alarm?cancel=1')
    .then(res => res.json())
    .then(data => {
      alarmSet = false;
      alarmTime = '';
      document.getElementById('alarm-status').textContent = '未设置';
      alert(data.msg || '闹铃已取消');
    });
}


function fetchAlarmStatus() {
  fetch('/alarm_status?_=' + Date.now())
    .then(res => res.json())
    .then(data => {
      if (data.set && data.time) {
        alarmSet = true;
        alarmTime = data.time;
        document.getElementById('alarm-status').textContent = `已设置：${data.time}`;
      } else {
        alarmSet = false;
        alarmTime = '';
        document.getElementById('alarm-status').textContent = '未设置';
      }
    });
}

function updateSensorStatus() {
  fetch('/sensor_status')
    .then(res => res.json())
    .then(data => {
      const el = document.getElementById('sensor-status');
      if (data.online) {
        el.textContent = '在线';
        el.className = 'value online';
      } else {
        el.textContent = '离线';
        el.className = 'value offline';
      }
    });
}

window.addEventListener('DOMContentLoaded', () => {
  document.getElementById('led-mode-btn').textContent = 'LED自动';
  document.getElementById('buzzer-mode-btn').textContent = '蜂鸣器自动';
  document.getElementById('led-on-btn').disabled = true;
  document.getElementById('led-off-btn').disabled = true;
  document.getElementById('buzzer-on-btn').disabled = true;
  document.getElementById('buzzer-off-btn').disabled = true;
  // 初始化空调状态显示
  const acEl = document.getElementById('ac-state');
  if (acEl) acEl.textContent = '--';
  const acBtn = document.getElementById('ac-toggle-btn');
  if (acBtn) acBtn.textContent = '打开空调';
  
  // 初始化屏幕状态显示
  const screenEl = document.getElementById('screen-state');
  if (screenEl) screenEl.textContent = '--';
  const screenBtn = document.getElementById('screen-toggle-btn');
  if (screenBtn) screenBtn.textContent = '打开屏幕';
  
  // 注意：现在通过后端服务器转发MQTT消息
});

setInterval(fetchData, 3000);
fetchData();
setInterval(fetchAlarmStatus, 5000);
window.addEventListener('DOMContentLoaded', fetchAlarmStatus);
setInterval(updateSensorStatus, 3000);
window.addEventListener('DOMContentLoaded', updateSensorStatus);