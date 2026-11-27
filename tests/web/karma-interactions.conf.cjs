// Offline browser coverage for owned interaction controllers.
module.exports = config => config.set({
  frameworks:['mocha'],
  files:['node_modules/chai/chai.js','node_modules/jquery/dist/jquery.js',{pattern:'test-InteractionControllers.js'}],
  reporters:['spec'],browsers:['ChromeHeadless'],singleRun:true,browserNoActivityTimeout:30000,
  client:{mocha:{timeout:5000}},
});
