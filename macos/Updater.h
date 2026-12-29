// Sparkle owns the download, signature checks, staging and atomic install.
// The app only exposes a restart action after the installer has staged it.
#define BUILDING_SPARKLE_SOURCES_EXTERNALLY 1
#import "../build/SparkleHeaders/SPUUpdater.h"
#import "../build/SparkleHeaders/SPUUpdaterDelegate.h"
#import "../build/SparkleHeaders/SUAppcastItem.h"
#import "../build/SparkleHeaders/SUUpdatePermissionResponse.h"

@interface CloudUpdates : NSObject <SPUUpdaterDelegate, SPUUserDriver>
@property(nonatomic, strong) SPUUpdater *engine;
@property(nonatomic, copy) void (^install)(void);
@property(nonatomic, copy) NSString *version;
@property(nonatomic) BOOL restarting;
- (void)restart;
@end

static CloudUpdates *updates;
static void updateChanged(void) {
    if (![events containsObject:@(-6)]) enqueue(-6);
}
static BOOL validReleaseURL(NSString *feed, NSURL *url) {
    NSString *suffix=@"/releases/latest/download/appcast.xml";
    if (![feed hasPrefix:@"https://github.com/"] || ![feed hasSuffix:suffix]) return NO;
    NSString *repo=[feed substringToIndex:feed.length-suffix.length];
    NSString *base=[repo stringByAppendingString:@"/releases/download/"];
    return [url.absoluteString hasPrefix:base] && !url.query && !url.fragment &&
        [url.lastPathComponent isEqual:@"Cloudy.dmg"] && url.pathComponents.count==7;
}
@implementation CloudUpdates
- (BOOL)updater:(SPUUpdater *)sender shouldProceedWithUpdate:(SUAppcastItem *)item
    updateCheck:(SPUUpdateCheck)kind error:(NSError **)error {
    NSString *feed=[NSBundle.mainBundle objectForInfoDictionaryKey:@"SUFeedURL"];
    if (item.signingValidationStatus==SPUAppcastSigningValidationStatusSucceeded &&
        validReleaseURL(feed,item.fileURL) && !item.informationOnlyUpdate &&
        [item.installationType isEqual:@"application"]) return YES;
    if (error) *error=[NSError errorWithDomain:@"app.cloudy.updates" code:1
        userInfo:@{NSLocalizedDescriptionKey:@"Untrusted update source."}];
    return NO;
}
- (BOOL)updater:(SPUUpdater *)sender willInstallUpdateOnQuit:(SUAppcastItem *)item
    immediateInstallationBlock:(void (^)(void))handler {
    self.version=item.displayVersionString;
    self.install=handler;
    self.restarting=NO;
    updateChanged();
    return YES;
}
- (void)restart {
    if (!self.install || self.restarting) return;
    self.restarting=YES;
    // Let the disabled button paint before Sparkle sends the quit event.
    dispatch_async(dispatch_get_main_queue(), ^{
        if (self.restarting && self.install) self.install();
    });
}
- (void)clear {
    if (!self.install && !self.restarting) return;
    self.install=nil;
    self.version=nil;
    self.restarting=NO;
    updateChanged();
}
- (void)updater:(SPUUpdater *)sender didAbortWithError:(NSError *)error {
    [self clear];
}
- (void)updater:(SPUUpdater *)sender didFinishUpdateCycleForUpdateCheck:(SPUUpdateCheck)kind error:(NSError *)error {
    if (error) [self clear];
}
// No stock alerts, browser fallback or interactive privilege escalation.
// If a check fails or the feed vanishes, the next scheduled check can retry.
- (void)showUpdaterError:(NSError *)error acknowledgement:(void (^)(void))ack {
    [self clear]; ack();
}
- (void)showUpdateNotFoundWithError:(NSError *)error acknowledgement:(void (^)(void))ack { ack(); }
- (void)showUpdatePermissionRequest:(SPUUpdatePermissionRequest *)request reply:(void (^)(SUUpdatePermissionResponse *))reply {
    reply([[NSClassFromString(@"SUUpdatePermissionResponse") alloc] initWithAutomaticUpdateChecks:YES
        automaticUpdateDownloading:@YES sendSystemProfile:NO]);
}
- (void)showUpdateFoundWithAppcastItem:(SUAppcastItem *)item state:(SPUUserUpdateState *)state
    reply:(void (^)(SPUUserUpdateChoice))reply {
    reply(SPUUserUpdateChoiceDismiss);
}
- (void)showReadyToInstallAndRelaunch:(void (^)(SPUUserUpdateChoice))reply { reply(SPUUserUpdateChoiceDismiss); }
- (void)showUpdateInstalledAndRelaunched:(BOOL)relaunched acknowledgement:(void (^)(void))ack { ack(); }
- (void)showUserInitiatedUpdateCheckWithCancellation:(void (^)(void))cancel { cancel(); }
- (void)showUpdateReleaseNotesWithDownloadData:(SPUDownloadData *)data {}
- (void)showUpdateReleaseNotesFailedToDownloadWithError:(NSError *)error {}
- (void)showDownloadInitiatedWithCancellation:(void (^)(void))cancel {}
- (void)showDownloadDidReceiveExpectedContentLength:(uint64_t)length {}
- (void)showDownloadDidReceiveDataOfLength:(uint64_t)length {}
- (void)showDownloadDidStartExtractingUpdate {}
- (void)showExtractionReceivedProgress:(double)progress {}
- (void)showInstallingUpdateWithApplicationTerminated:(BOOL)terminated retryTerminatingApplication:(void (^)(void))retry {}
- (void)dismissUpdateInstallation {}
@end

static void startUpdates(void) {
    NSBundle *app=NSBundle.mainBundle;
    if (capturing || updates || ![app objectForInfoDictionaryKey:@"SUFeedURL"]) return;
    NSString *path=[app.privateFrameworksPath stringByAppendingPathComponent:@"Sparkle.framework"];
    if (!path || ![[NSBundle bundleWithPath:path] loadAndReturnError:nil]) return;
    CloudUpdates *driver=[CloudUpdates new];
    driver.engine=[[NSClassFromString(@"SPUUpdater") alloc] initWithHostBundle:app
        applicationBundle:app userDriver:driver delegate:driver];
    NSError *error=nil;
    if (![driver.engine startUpdater:&error]) return;
    updates=driver;
    NSDate *last=driver.engine.lastUpdateCheckDate;
    if (driver.engine.automaticallyChecksForUpdates && (!last || -last.timeIntervalSinceNow >= 900))
        [driver.engine checkForUpdatesInBackground];
}
int cloudy_update_status(void) {
    return updates.restarting ? 2 : (updates.install ? 1 : 0);
}
void cloudy_restart(void) { @autoreleasepool { [updates restart]; } }

// The summary ships in the signed app, so it is available on the first
// launch even when the updated app starts offline. Sparkle orders builds
// numerically, including releases where the public version started over.
static NSString *const presentedBuildKey=@"cloudy.lastPresentedBuild";
static BOOL pendingReleaseNote(NSUserDefaults *defaults,NSInteger build) {
    NSInteger last=[defaults integerForKey:presentedBuildKey];
    if(build<=last)return NO;
    // Earlier versions did not store a build number. Check for an existing
    // connection or a previous Sparkle run before starting the updater.
    if(last || [defaults dataForKey:profileKey] || [defaults objectForKey:@"SULastCheckTime"] ||
        [defaults boolForKey:@"SUHasLaunchedBefore"])return YES;
    [defaults setInteger:build forKey:presentedBuildKey];
    return NO;
}
static NSInteger currentBuild(void) {
    return [[NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleVersion"] integerValue];
}
int cloudy_upgraded(void) { @autoreleasepool {
    if(capturing || ![[NSBundle.mainBundle objectForInfoDictionaryKey:@"CloudyReleaseNote"] length])return 0;
    return pendingReleaseNote(NSUserDefaults.standardUserDefaults,currentBuild());
}}
void cloudy_note_shown(void) { @autoreleasepool {
    if(!capturing && panel.visible)[NSUserDefaults.standardUserDefaults setInteger:currentBuild() forKey:presentedBuildKey];
}}
