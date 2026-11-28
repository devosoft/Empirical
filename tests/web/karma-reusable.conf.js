// Focused, offline browser suite using the repository's existing test dependencies.
module.exports = config => config.set({
  frameworks: ['mocha'],
  files: [
    'node_modules/chai/chai.js',
    'node_modules/jquery/dist/jquery.js',
    {pattern: `${config.filename || 'test-ReusableControls'}.js`},
  ],
  reporters: ['spec'],
  customLaunchers: {
    ChromeHeadlessHiDPI: {base: 'ChromeHeadless', flags: ['--force-device-scale-factor=1.5']},
  },
  browsers: ['ChromeHeadless', 'ChromeHeadlessHiDPI'],
  singleRun: true,
  browserNoActivityTimeout: 30000,
  client: {mocha: {timeout: 5000}},
});
