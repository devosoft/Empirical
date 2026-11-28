// Offline browser regression, also run by make test-web in CI.
module.exports = config => config.set({
  basePath: '../../',
  frameworks: ['mocha'],
  plugins: [
    require('../../third-party/node_modules/karma-mocha'),
    require('../../third-party/node_modules/karma-chrome-launcher'),
  ],
  files: [
    'third-party/node_modules/chai/chai.js',
    'tests/web/test-RawImage.js',
    {pattern: 'tests/web/assets/raw-image.svg', included: false},
  ],
  proxies: {'/assets/': '/base/tests/web/assets/'},
  reporters: ['dots'],
  browsers: ['ChromeHeadless'],
  singleRun: true,
  browserNoActivityTimeout: 30000,
  client: {mocha: {timeout: 5000}},
});
