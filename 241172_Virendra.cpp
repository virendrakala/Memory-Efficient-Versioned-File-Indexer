#include <iostream>
#include <fstream>
#include <unordered_map>
#include <map>
#include <vector>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <cctype>

using namespace std;

/*
 BufferedFileReader
 This class is responsible for reading the input file incrementally
 using a fixed-size buffer. It ensures that the entire file is never
 loaded into memory at once.
*/

class BufferedFileReader {

private:
    ifstream file;
    size_t bufferSize;

public:

    BufferedFileReader(const string &path, int bufKB) {

        // Ensure buffer size stays within assignment constraints
        if(bufKB < 256 || bufKB > 1024)
            throw runtime_error("Buffer size must be between 256 and 1024 KB");

        bufferSize = bufKB * 1024;

        // Open the file
        file.open(path);

        if(!file)
            throw runtime_error("Failed to open file");
    }

    bool readChunk(vector<char> &buffer, size_t &bytesRead) {

        // Resize buffer to the required size
        buffer.resize(bufferSize);

        // Read the next chunk of the file
        file.read(buffer.data(), bufferSize);

        bytesRead = file.gcount();

        // Return true if some bytes were read
        return bytesRead > 0;
    }
};

/*
 VersionedIndexer
 Stores word-frequency indexes for multiple versions of files.
 Each version name maps to its own word-frequency table.
*/

class VersionedIndexer {

private:
    map<string, unordered_map<string,int>> index;

public:

    // Add a new version along with its word-frequency index
    void addVersion(const string &version,
                    const unordered_map<string,int> &data) {

        index[version] = data;
    }

    // Return frequency of a word in a given version
    int getWordCount(const string &version, const string &word) {

        if(index[version].count(word))
            return index[version][word];

        return 0;
    }

    // Access the index map for a version
    unordered_map<string,int>& getIndex(const string &version) {

        return index[version];
    }
};

/*
 Tokenizer
 Processes characters from the buffer and extracts valid words.
 Words are defined as alphanumeric sequences and are converted
 to lowercase for case-insensitive matching.
*/

class Tokenizer {

public:

    void processBuffer(vector<char> &buffer,
                       size_t bytes,
                       unordered_map<string,int> &freq,
                       string &carryWord) {

        // Start with leftover characters from previous buffer
        string current = carryWord;

        for(size_t i=0;i<bytes;i++){

            char c = buffer[i];

            // If the character is alphanumeric, continue building the word
            if(isalnum(c)){

                current += tolower(c);
            }
            else{

                // Non-alphanumeric character marks end of a word
                if(!current.empty()){

                    freq[current]++;
                    current.clear();
                }
            }
        }

        // Save incomplete word to continue in next buffer
        carryWord = current;
    }
};

/*
 Query Base Class
 Abstract base class representing a query.
 Derived classes implement specific query behaviors.
*/

class Query {

public:

    virtual void execute(VersionedIndexer &indexer) = 0;

    virtual ~Query(){}
};

/*
 WordQuery
 Returns the frequency of a given word in a specified version.
*/

class WordQuery : public Query {

private:
    string version;
    string word;

public:

    WordQuery(string v,string w){

        version=v;
        word=w;
    }

    void execute(VersionedIndexer &indexer) override {

        cout<<"Version: "<<version<<endl;

        cout<<"Count: "<<indexer.getWordCount(version,word)<<endl;
    }
};

/*
 DiffQuery
 Computes the difference in word frequency between two versions.
*/

class DiffQuery : public Query {

private:
    string v1,v2;
    string word;

public:

    DiffQuery(string a,string b,string w){

        v1=a;
        v2=b;
        word=w;
    }

    void execute(VersionedIndexer &indexer) override {

        int diff =
            indexer.getWordCount(v2,word) -
            indexer.getWordCount(v1,word);

        cout<<"Difference ("<<v2<<" - "<<v1<<"): "<<diff<<endl;
    }
};

/*
 Template function for sorting and printing Top-K results.
*/

template<typename T>

void printTopK(vector<pair<string,T>> &arr,int k){

    sort(arr.begin(),arr.end(),
        [](auto &a,auto &b){

            if(a.second != b.second)
                return a.second > b.second;

            return a.first < b.first;
        });

    for(int i=0;i<k && i<arr.size();i++)
        cout<<arr[i].first<<" "<<arr[i].second<<endl;
}

/*
 TopQuery
 Displays the Top-K most frequent words in a version.
*/

class TopQuery : public Query {

private:
    string version;
    int k;

public:

    TopQuery(string v,int top){

        version=v;
        k=top;
    }

    void execute(VersionedIndexer &indexer) override {

        auto &mp=indexer.getIndex(version);

        vector<pair<string,int>> arr(mp.begin(),mp.end());

        cout<<"Top-"<<k<<" words in version "<<version<<":"<<endl;

        printTopK(arr,k);
    }
};

/*
 BuildIndex
 Reads the file using buffered reading and constructs
 the word-frequency map.
*/

unordered_map<string,int> buildIndex(string file,int bufferKB){

    BufferedFileReader reader(file,bufferKB);

    Tokenizer tokenizer;

    unordered_map<string,int> freq;

    vector<char> buffer;

    size_t bytes;

    string carryWord="";

    // Process file chunk by chunk
    while(reader.readChunk(buffer,bytes)){

        tokenizer.processBuffer(buffer,bytes,freq,carryWord);
    }

    // Handle any remaining word after the final buffer
    if(!carryWord.empty())
        freq[carryWord]++;

    return freq;
}

/*
 Main Function
 Parses command-line arguments, builds indexes,
 and executes the requested query.
*/

int main(int argc,char* argv[]){

    try{

        string file,file1,file2;
        string version,version1,version2;
        string queryType,word;

        int buffer=256,topk=10;

        // Parse command-line arguments
        for(int i=1;i<argc;i++){

            if(strcmp(argv[i],"--file")==0)
                file=argv[++i];

            else if(strcmp(argv[i],"--file1")==0)
                file1=argv[++i];

            else if(strcmp(argv[i],"--file2")==0)
                file2=argv[++i];

            else if(strcmp(argv[i],"--version")==0)
                version=argv[++i];

            else if(strcmp(argv[i],"--version1")==0)
                version1=argv[++i];

            else if(strcmp(argv[i],"--version2")==0)
                version2=argv[++i];

            else if(strcmp(argv[i],"--buffer")==0)
                buffer=stoi(argv[++i]);

            else if(strcmp(argv[i],"--query")==0)
                queryType=argv[++i];

            else if(strcmp(argv[i],"--word")==0){

                word=argv[++i];

                // Convert query word to lowercase
                for(char &c:word)
                    c=tolower(c);
            }

            else if(strcmp(argv[i],"--top")==0)
                topk=stoi(argv[++i]);
        }

        auto start = chrono::high_resolution_clock::now();

        VersionedIndexer indexer;

        // Build index depending on query type
        if(queryType=="word" || queryType=="top"){

            auto freq=buildIndex(file,buffer);

            indexer.addVersion(version,freq);
        }

        else if(queryType=="diff"){

            auto freq1=buildIndex(file1,buffer);
            auto freq2=buildIndex(file2,buffer);

            indexer.addVersion(version1,freq1);
            indexer.addVersion(version2,freq2);
        }

        // Create appropriate query object
        Query *q;

        if(queryType=="word")
            q=new WordQuery(version,word);

        else if(queryType=="top")
            q=new TopQuery(version,topk);

        else if(queryType=="diff")
            q=new DiffQuery(version1,version2,word);

        else
            throw runtime_error("Invalid query");

        // Execute query
        q->execute(indexer);

        delete q; // Free allocated memory

        auto end = chrono::high_resolution_clock::now();

        chrono::duration<double> diff = end-start;

        cout<<"Buffer Size (KB): "<<buffer<<endl;
        cout<<"Execution Time (s): "<<diff.count()<<endl;
    }

    catch(exception &e){

        cout<<"Error: "<<e.what()<<endl;
    }
}