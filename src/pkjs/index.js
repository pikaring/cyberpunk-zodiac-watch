// Settings page (GitHub Pages: docs/config.html). It returns JSON like
// {"mode":0,"zodiac":0,"work_sec":1500,"rest_sec":300,"wake":360,"start":525,"lunch_start":720,
//  "lunch_end":780,"end":1035,"sleep":1410}; times are minutes from midnight.
var CONFIG_URL = 'https://pikaring.github.io/cyberpunk-zodiac-watch/config.html';

function getConfig() {
  var raw = localStorage.getItem('config');
  try {
    return raw ? JSON.parse(raw) : {};
  } catch (e) {
    return {};
  }
}

Pebble.addEventListener('showConfiguration', function() {
  var cfg = getConfig();
  var q = [];
  for (var k in cfg) {
    if (cfg.hasOwnProperty(k)) q.push(k + '=' + encodeURIComponent(cfg[k]));
  }
  // The version parameter keeps the browser from showing a cached old page
  q.push('v=' + new Date().getTime());
  Pebble.openURL(CONFIG_URL + '?' + q.join('&'));
});

Pebble.addEventListener('webviewclosed', function(e) {
  if (!e || !e.response || e.response === 'CANCELLED') return;

  var cfg;
  try {
    cfg = JSON.parse(decodeURIComponent(e.response));
  } catch (err) {
    console.log('Config parse error: ' + err);
    return;
  }
  localStorage.setItem('config', JSON.stringify(cfg));

  var mode = parseInt(cfg.mode, 10) || 0;
  var dict = { 'KEY_MODE': mode, 'KEY_ZODIAC': parseInt(cfg.zodiac, 10) === 1 ? 1 : 0 };
  if (mode === 1) {
    dict['KEY_WORK_SEC'] = parseInt(cfg.work_sec, 10);
    dict['KEY_REST_SEC'] = parseInt(cfg.rest_sec, 10);
  } else if (mode === 2) {
    dict['KEY_TIME_WAKE'] = parseInt(cfg.wake, 10);
    dict['KEY_TIME_START'] = parseInt(cfg.start, 10);
    dict['KEY_TIME_LUNCH_START'] = parseInt(cfg.lunch_start, 10);
    dict['KEY_TIME_LUNCH_END'] = parseInt(cfg.lunch_end, 10);
    dict['KEY_TIME_END'] = parseInt(cfg.end, 10);
    dict['KEY_TIME_SLEEP'] = parseInt(cfg.sleep, 10);
  }
  Pebble.sendAppMessage(dict, function() {
    console.log('Config sent');
  }, function() {
    console.log('Config send failed');
  });
});
